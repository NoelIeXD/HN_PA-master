// The Neighbor's behaviors - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe).
//
// Deviations from the original are limited to what would crash it: null objects that the original dereferences are
// skipped, and a behavior that replaced the whole tree from inside an update returns instead of going on with its
// deleted parents. Destructors do not touch the engine while the Neighbor itself is being destroyed.

#include "HelloNeighbour.h"
#include "Behaviors.h"
#include "Sosed.h"
#include "Characters.h"
#include "FlatObject.h"
#include "PathManager.h"
#include "GameActors.h"
#include "GameModes.h"

// ============================================================================================ helpers

namespace
{
	// AActor::GetActorLocation; a null actor (where the original crashes) reads as the origin
	FVector LocationOf(const AActor* Actor)
	{
		return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
	}

	float ScaledHalfHeight(ACharacter* Character)
	{
		return Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	}

	// Yaw of a use point of the object; the object's yaw for -1 (FUN_14010E9F0)
	float GetActionPointYaw(AFlatObject* Object, int32 Index)
	{
		float Yaw = Object->GetActorRotation().Yaw;
		if (-1 < Index)
		{
			Yaw = Yaw + Object->FlatComponent->actionPoints[Index].rotation;
		}
		return Yaw;
	}

	// The door's center in the world (FUN_14010EA80)
	FVector GetDoorCenter(AFlatDoor* Door)
	{
		const FVector Location = Door->GetActorLocation();
		const FVector Offset = Door->GetActorRotation().RotateVector(Door->doorCenterPoint);
		return FVector(Location.X + Offset.X, Location.Y + Offset.Y, Location.Z + Offset.Z);
	}

	// The window's center in the world (FUN_1401100A0)
	FVector GetWindowCenter(AFlatWindow* Window)
	{
		const FVector Location = Window->GetActorLocation();
		const FVector Offset = Window->GetActorRotation().RotateVector(Window->windowCenterPoint);
		return FVector(Location.X + Offset.X, Location.Y + Offset.Y, Location.Z + Offset.Z);
	}

	// The room marker (tag room_center) nearest to Location, 2D (FUN_140118990)
	FVector FindNearestRoomCenter(const FVector& Location)
	{
		AMarker* Nearest = nullptr;
		float NearestDistance = -1.f;
		for (TObjectIterator<AMarker> It; It; ++It)
		{
			AMarker* Marker = *It;
			if (!Marker->IsActorInitialized() || !Marker->ActorHasTag(FName(TEXT("room_center"))))
			{
				continue;
			}
			const FVector MarkerLocation = Marker->GetActorLocation();
			const float Distance = FMath::Sqrt((Location.X - MarkerLocation.X) * (Location.X - MarkerLocation.X)
				+ (Location.Y - MarkerLocation.Y) * (Location.Y - MarkerLocation.Y));
			if (!Nearest || Distance < NearestDistance)
			{
				Nearest = Marker;
				NearestDistance = Distance;
			}
		}
		return Nearest ? Nearest->GetActorLocation() : FVector::ZeroVector;
	}

	// Where to search a spot of the trap placer: a meter to a random side of a door, two meters in front of a window,
	// or the spot itself (FUN_14010DF60)
	FVector GetSearchPointLocation(const FTrapperEntry* Entry)
	{
		if (!Entry->Door)
		{
			if (!Entry->Window)
			{
				return Entry->Location;
			}
			FRotator Rotation = Entry->Window->GetActorRotation();
			Rotation.Yaw = Rotation.Yaw + 90.f;
			const FVector Side = Rotation.Vector();
			const FVector Offset(Side.X * 200.f, Side.Y * 200.f, Side.Z * 200.f);
			const FVector Center = GetWindowCenter(Entry->Window);
			return FVector(Center.X - Offset.X, Center.Y - Offset.Y, Center.Z - Offset.Z);
		}
		if (0 < FMath::Rand() % 2)
		{
			const FVector Direction = Entry->Door->GetOpenDirection();
			const FVector Center = GetDoorCenter(Entry->Door);
			return FVector(Direction.X * 100.f + Center.X, Direction.Y * 100.f + Center.Y, Direction.Z * 100.f + Center.Z);
		}
		const FVector Direction = Entry->Door->GetOpenDirection();
		const FVector Offset(Direction.X * 100.f, Direction.Y * 100.f, Direction.Z * 100.f);
		const FVector Center = GetDoorCenter(Entry->Door);
		return FVector(Center.X - Offset.X, Center.Y - Offset.Y, Center.Z - Offset.Z);
	}

	// Switches a radio or an ultraviolet lamp (inlined in the original)
	void SetInteractiveActive(AFlatObject* Object, bool bActive)
	{
		AFlatInteractive* Interactive = Cast<AFlatInteractive>(Object);
		if (!Interactive)
		{
			return;
		}
		Interactive->bActive = bActive;
		Interactive->OnActiveChanged(bActive);
	}

	// A door the Neighbor opens drops its trap bucket (inlined in FBehHindrance::Update)
	void DetachBucket(AFlatTrapBucket* Bucket)
	{
		if (!Bucket)
		{
			return;
		}
		AFlatDoor* LinkedDoor = Bucket->linkDoor;
		const int32 Part = Bucket->linkDoorPartIndex;
		if (LinkedDoor)
		{
			if (Part == 0)
			{
				LinkedDoor->linkDoorBucket1 = nullptr;
			}
			else
			{
				LinkedDoor->linkDoorBucket2 = nullptr;
			}
		}
		Bucket->linkDoorPartIndex = Part;
		Bucket->linkDoor = nullptr;
		Bucket->SetMode(EFlatObjectMode::FOM_Free);
	}

	// The attack check at the end of the round scripts: the player is seen right after a noise, or is spotted, while
	// inside the house area (end of 0x141440 / 0x142390). True when the attack started.
	bool CheckRoundAttack(ASosed* Sosed, ATrapper* Trapper, float& NoiseTimer, float DeltaSeconds)
	{
		if (0.f < NoiseTimer)
		{
			NoiseTimer = NoiseTimer - DeltaSeconds;
			if (NoiseTimer <= 0.f && Sosed->GetHumanVisibility(Sosed->Human, true) != 0.f && Trapper
				&& Trapper->IsInsideHouseArea(LocationOf(Sosed->Human)))
			{
				Sosed->StartAttack();
				return true;
			}
		}
		if (Sosed->DetectionState != 2)
		{
			return false;
		}
		if (!Trapper || !Trapper->IsInsideHouseArea(LocationOf(Sosed->Human)))
		{
			return false;
		}
		Sosed->StartAttack();
		return true;
	}

	// The next spot of a search list: its cupboard is checked, else its bed, else he walks there (FBehReactionPoint::
	// NextSearchPoint 0x146960 and its copies). Returns the new state: 1 checking, 0 walking.
	int32 StartSearchPoint(FBehavior* Behavior, ASosed* Sosed, FTrapperEntry* Entry)
	{
		if (Entry->Cupboard)
		{
			Behavior->SetChild(new FBehCheckCupboard(Sosed, Entry->Cupboard));
			return 1;
		}
		if (Entry->Bed)
		{
			Behavior->SetChild(new FBehCheckBed(Sosed, Entry->Bed));
			return 1;
		}
		Behavior->SetChild(new FBehComplexMove(Sosed, GetSearchPointLocation(Entry)));
		return 0;
	}
}

// ============================================================================================ FBehavior

FBehavior::FBehavior(ASosed* InSosed, const TCHAR* InName)
	: Sosed(InSosed)
	, Child(nullptr)
	, bFinished(false)
	, Name(InName)
{
}

// 0x10A2E0
FBehavior::~FBehavior()
{
	if (Child)
	{
		delete Child;
	}
}

// 0x144810
void FBehavior::Update(float DeltaSeconds)
{
	UpdateChild(DeltaSeconds);
}

// 0x120230
bool FBehavior::CanBeInterrupted()
{
	if (Child)
	{
		return Child->CanBeInterrupted();
	}
	return true;
}

// 0x126B70
void FBehavior::OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	NoiseChild(Category, Location, Source);
}

// 0x127260
void FBehavior::OnObjectMoved(AFlatObject* Object)
{
	ObjectMovedChild(Object);
}

// 0x1250A0
void FBehavior::OnGameAction(const FString& Action)
{
	GameActionChild(Action);
}

// 0x1310B0
void FBehavior::SetChild(FBehavior* NewChild)
{
	if (Child)
	{
		delete Child;
	}
	Child = NewChild;
}

// 0x119290
FString FBehavior::GetDebugPath() const
{
	if (!Child || Child->bFinished)
	{
		return FString(TEXT("\"")) + Name + TEXT("\"");
	}
	return FString(TEXT("\"")) + Name + TEXT("\" -> ") + Child->GetDebugPath();
}

bool FBehavior::UpdateChild(float DeltaSeconds)
{
	if (bFinished || !Child)
	{
		return true;
	}
	ASosed* const Owner = Sosed;
	const int32 Serial = Owner->RootSerial;
	Child->Update(DeltaSeconds);
	return Owner->RootSerial == Serial;
}

bool FBehavior::NoiseChild(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	if (bFinished || !Child)
	{
		return true;
	}
	ASosed* const Owner = Sosed;
	const int32 Serial = Owner->RootSerial;
	Child->OnNoise(Category, Location, Source);
	return Owner->RootSerial == Serial;
}

bool FBehavior::ObjectMovedChild(AFlatObject* Object)
{
	if (bFinished || !Child)
	{
		return true;
	}
	ASosed* const Owner = Sosed;
	const int32 Serial = Owner->RootSerial;
	Child->OnObjectMoved(Object);
	return Owner->RootSerial == Serial;
}

bool FBehavior::GameActionChild(const FString& Action)
{
	if (bFinished || !Child)
	{
		return true;
	}
	ASosed* const Owner = Sosed;
	const int32 Serial = Owner->RootSerial;
	Child->OnGameAction(Action);
	return Owner->RootSerial == Serial;
}

// ============================================================================================ FBehWait

// 0x107340
FBehWait::FBehWait(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("Wait"))
	, Time(InTime)
{
}

// 0x144830
void FBehWait::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!bFinished)
	{
		Time = Time - DeltaSeconds;
		if (Time <= 0.f)
		{
			bFinished = true;
		}
	}
}

// ============================================================================================ FBehAnim

// 0x100470
FBehAnim::FBehAnim(ASosed* InSosed, UAnimationAsset* InAnim, int32 InCount, bool bInAutoDefault)
	: FBehavior(InSosed, TEXT("BehAnim"))
	, Count(InCount)
	, bAutoDefault(bInAutoDefault)
	, Anim(InAnim)
{
	InSosed->GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	InSosed->GetMesh()->PlayAnimation(Anim, false);
}

// 0x10A240 (FUN_140108C30)
FBehAnim::~FBehAnim()
{
	if (bAutoDefault && !Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x13B070
void FBehAnim::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (!Sosed->GetMesh()->IsPlaying())
	{
		Count--;
		if (Count == 0)
		{
			bFinished = true;
			return;
		}
		Sosed->GetMesh()->PlayAnimation(Anim, false);
	}
}

// ============================================================================================ FBehSimpleMove

// 0x106CB0
FBehSimpleMove::FBehSimpleMove(ASosed* InSosed, const FVector& InLocation)
	: FBehavior(InSosed, TEXT("SimpleMove"))
	, Object(nullptr)
	, Location(FVector::ZeroVector)
	, bObject(false)
	, State(0)
	, PointIndex(0)
	, bJumping(false)
	, JumpIndex(0)
{
	Init(nullptr, false, InLocation, nullptr, 0);
}

// 0x106DD0
FBehSimpleMove::FBehSimpleMove(ASosed* InSosed, const FVector& InLocation, const FHNPath& InPath, int32 Result)
	: FBehavior(InSosed, TEXT("SimpleMove"))
	, Object(nullptr)
	, Location(FVector::ZeroVector)
	, bObject(false)
	, State(0)
	, PointIndex(0)
	, bJumping(false)
	, JumpIndex(0)
{
	Init(nullptr, false, InLocation, &InPath, Result);
}

// 0x106F00
FBehSimpleMove::FBehSimpleMove(ASosed* InSosed, AFlatObject* InObject, const FHNPath& InPath, int32 Result)
	: FBehavior(InSosed, TEXT("SimpleMove"))
	, Object(nullptr)
	, Location(FVector::ZeroVector)
	, bObject(false)
	, State(0)
	, PointIndex(0)
	, bJumping(false)
	, JumpIndex(0)
{
	Init(InObject, true, FVector::ZeroVector, &InPath, Result);
}

// 0x115A00: a path that ends at a hindrance ("not quite correct movement") is reported on screen
void FBehSimpleMove::Init(AFlatObject* InObject, bool bInObject, const FVector& InLocation, const FHNPath* InPath, int32 Result)
{
	Object = InObject;
	bObject = bInObject;
	Location = InLocation;
	if (!InPath)
	{
		const bool bAggressive = Sosed->bAggressive;
		const FVector SosedLocation = Sosed->GetActorLocation();
		APathManager* PathManager = HN::FindPathManager();
		if (!PathManager)
		{
			bFinished = true;
			State = 2;
			return;
		}
		if (!bInObject)
		{
			FHNCell* From = PathManager->FindCell(SosedLocation, PathManager->characterCapsuleRadius);
			FHNCell* To = PathManager->FindCell(Location, PathManager->characterCapsuleRadius);
			if (!From || !To)
			{
				bFinished = true;
				State = 2;
				return;
			}
			Result = PathManager->FindPath(From, To, bAggressive, Path);
		}
		else
		{
			Result = Object ? PathManager->FindPathToObject(SosedLocation, Object, bAggressive, Path) : 0;
		}
	}
	else
	{
		Path = *InPath;
	}
	if (Result == 0 || Path.Points.Num() < 1)
	{
		bFinished = true;
		State = 2;
		return;
	}
	if (Result == 2)
	{
		const FString Target = bInObject ? InObject->GetName() : InLocation.ToString();
		const FString Start = Sosed->GetActorLocation().ToString();
		// "Не очень корректное движение! Старт: (" ... ").Цель : (" ... ")."
		const FString Message = FString(TEXT("\x041D\x0435 \x043E\x0447\x0435\x043D\x044C \x043A\x043E\x0440\x0440\x0435\x043A\x0442\x043D\x043E\x0435 "))
			+ TEXT("\x0434\x0432\x0438\x0436\x0435\x043D\x0438\x0435! \x0421\x0442\x0430\x0440\x0442: (") + Start
			+ TEXT(").\x0426\x0435\x043B\x044C : (") + Target + TEXT(").");
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor(255, 182, 193, 255), Message);
		}
	}
	PointIndex = 1 < Path.Points.Num() ? 1 : 0;
	CheckJump();
	State = 0;
}

// 0x1120E0: from a window cell (or right after one) he jumps to the first lower point past the window cells, or to the
// last point that is not a window cell
void FBehSimpleMove::CheckJump()
{
	const int32 Index = PointIndex;
	const int32 Count = Path.Points.Num();
	bJumping = false;
	if (Count <= Index)
	{
		return;
	}
	int32 Target = -1;
	if (Path.Points[Index].Type == 2)
	{
		for (int32 i = Index + 1; i < Count; i++)
		{
			if (Path.Points[i].Type != 2)
			{
				Target = i;
				if (Path.Points[i].Location.Z < Path.Points[Index].Location.Z)
				{
					break;
				}
			}
		}
	}
	else
	{
		if (Index < 1 || Path.Points[Index - 1].Type != 2)
		{
			return;
		}
		for (int32 i = Index; i < Count; i++)
		{
			if (Path.Points[i].Type != 2)
			{
				Target = i;
				if (Path.Points[i].Location.Z < Path.Points[Index].Location.Z)
				{
					break;
				}
			}
		}
	}
	if (Target < 0)
	{
		return;
	}
	bJumping = true;
	JumpIndex = Target;
	const FVector& Point = Path.Points[Target].Location;
	const FVector JumpTarget(Point.X, Point.Y, ScaledHalfHeight(Sosed) + Point.Z);
	SetChild(new FBehJump(Sosed, JumpTarget, 60.f));
}

// 0x1326C0: at the last point he stands exactly at the place (not below his feet) or at the object's use point, facing it
void FBehSimpleMove::NextPoint()
{
	if (!bJumping)
	{
		PointIndex++;
	}
	else
	{
		PointIndex = JumpIndex + 1;
	}
	CheckJump();
	const FVector& Reached = Path.Points[PointIndex - 1].Location;
	Sosed->SetActorLocation(FVector(Reached.X, Reached.Y, ScaledHalfHeight(Sosed) + Reached.Z));
	if (PointIndex < Path.Points.Num())
	{
		return;
	}
	if (!bObject)
	{
		const FVector SosedLocation = Sosed->GetActorLocation();
		const float Feet = SosedLocation.Z - ScaledHalfHeight(Sosed) * 0.125f;
		if (Location.Z < Feet)
		{
			const FVector Current = Sosed->GetActorLocation();
			Sosed->SetActorLocation(FVector(Location.X, Location.Y, Current.Z));
		}
		else
		{
			Sosed->SetActorLocation(Location);
		}
	}
	else if (Object)
	{
		const int32 Nearest = Object->GetNearestActionPoint(Sosed->GetActorLocation());
		const FVector Point = Object->GetActionPointLocation(Nearest);
		const FVector Current = Sosed->GetActorLocation();
		Sosed->SetActorLocation(FVector(Point.X, Point.Y, Current.Z));
		const int32 Facing = Object->GetNearestActionPoint(Sosed->GetActorLocation());
		const float Yaw = GetActionPointYaw(Object, Facing);
		Sosed->TargetYaw = Yaw;
		Sosed->SetActorRotation(FRotator(0.f, Yaw, 0.f));
	}
	bFinished = true;
	State = 1;
}

// 0x143F70: walks toward the current point at the walk speed, facing the point (or, close to it, the next one); a point
// straight above is reached at once; standing still for two frames searches the path again
void FBehSimpleMove::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (bJumping)
	{
		if (Child && !Child->bFinished)
		{
			return;
		}
		SetChild(nullptr);
		NextPoint();
		return;
	}
	if (Path.Points.Num() <= PointIndex)
	{
		bFinished = true;
		State = 2;
		return;
	}
	const float HalfHeight = ScaledHalfHeight(Sosed);
	const FVector& Point = Path.Points[PointIndex].Location;
	const FVector Target(Point.X, Point.Y, HalfHeight + Point.Z);
	const FVector SosedLocation = Sosed->GetActorLocation();
	const FVector Delta(Target.X - SosedLocation.X, Target.Y - SosedLocation.Y, Target.Z - SosedLocation.Z);
	const FVector Direction = Delta.GetSafeNormal();
	const float Distance2D = FMath::Sqrt(Delta.Y * Delta.Y + Delta.X * Delta.X);
	FVector Facing;
	if (Sosed->GetCharacterMovement()->MaxWalkSpeed * 0.2f <= Distance2D || Path.Points.Num() <= PointIndex + 1)
	{
		Facing = FVector(Direction.X, Direction.Y, 0.f).GetSafeNormal2D();
	}
	else
	{
		const FVector& From = Path.Points[PointIndex].Location;
		const FVector& To = Path.Points[PointIndex + 1].Location;
		Facing = FVector(To.X - From.X, To.Y - From.Y, 0.f).GetSafeNormal2D();
	}
	const float Yaw = Facing.Rotation().Yaw;
	Sosed->TargetYaw = Yaw;
	Sosed->SetActorRotation(FRotator(0.f, Yaw, 0.f));
	const float Step = DeltaSeconds * Sosed->GetCharacterMovement()->MaxWalkSpeed;
	if (Distance2D <= Step && FMath::Abs(Target.Z - SosedLocation.Z) < ScaledHalfHeight(Sosed))
	{
		NextPoint();
		return;
	}
	if (Direction.Z <= 0.95f)
	{
		Sosed->SetActorLocation(FVector(Direction.X * Step + SosedLocation.X, Direction.Y * Step + SosedLocation.Y,
			Direction.Z * Step + SosedLocation.Z + 1.f));
	}
	else
	{
		Sosed->SetActorLocation(Target);
	}
	if (1 < Sosed->StillFrames)
	{
		Init(Object, bObject, Location, nullptr, 0);
	}
}

// 0x1200F0: not while he is climbing (more than 5 units off the point's height)
bool FBehSimpleMove::CanBeInterrupted()
{
	if (Child && !Child->CanBeInterrupted())
	{
		return false;
	}
	if (-1 < PointIndex && PointIndex < Path.Points.Num())
	{
		const FVector SosedLocation = Sosed->GetActorLocation();
		if (5.f < FMath::Abs((SosedLocation.Z - Path.Points[PointIndex].Location.Z) - ScaledHalfHeight(Sosed)))
		{
			return false;
		}
	}
	return true;
}

// ============================================================================================ FBehComplexMove

// 0x101A80
FBehComplexMove::FBehComplexMove(ASosed* InSosed, const FVector& InLocation)
	: FBehavior(InSosed, TEXT("ComplexMove"))
	, Location(FVector::ZeroVector), Yaw(0.f), bYaw(false), Object(nullptr), bObject(false), LastChangeTime(0.f)
	, State(1), Timer(0.f), HindranceObject(nullptr), PathManager(nullptr)
{
	Plan(nullptr, false, InLocation, 0.f, false);
}

// 0x101BB0
FBehComplexMove::FBehComplexMove(ASosed* InSosed, const FVector& InLocation, float InYaw)
	: FBehavior(InSosed, TEXT("ComplexMove"))
	, Location(FVector::ZeroVector), Yaw(0.f), bYaw(false), Object(nullptr), bObject(false), LastChangeTime(0.f)
	, State(1), Timer(0.f), HindranceObject(nullptr), PathManager(nullptr)
{
	Plan(nullptr, false, InLocation, InYaw, true);
}

// 0x101CE0
FBehComplexMove::FBehComplexMove(ASosed* InSosed, AFlatObject* InObject)
	: FBehavior(InSosed, TEXT("ComplexMove"))
	, Location(FVector::ZeroVector), Yaw(0.f), bYaw(false), Object(nullptr), bObject(false), LastChangeTime(0.f)
	, State(1), Timer(0.f), HindranceObject(nullptr), PathManager(nullptr)
{
	Plan(InObject, true, FVector::ZeroVector, 0.f, false);
}

// 0x101E10
FBehComplexMove::FBehComplexMove(ASosed* InSosed, AActor* InTarget)
	: FBehavior(InSosed, TEXT("ComplexMove"))
	, Location(FVector::ZeroVector), Yaw(0.f), bYaw(false), Object(nullptr), bObject(false), LastChangeTime(0.f)
	, State(1), Timer(0.f), HindranceObject(nullptr), PathManager(nullptr)
{
	Plan(nullptr, false, LocationOf(InTarget), 0.f, false);
}

// 0x1149B0: a free path is walked (SimpleMove); a path that ends at a door leads to the door's use point on this side,
// one that ends at a window crashes it, one blocked right away removes the hindrance; without any hindrance he waits
// 0.2 seconds and searches again
void FBehComplexMove::Plan(AFlatObject* InObject, bool bInObject, const FVector& InLocation, float InYaw, bool bInYaw)
{
	PathManager = HN::FindPathManager();
	Object = InObject;
	bObject = bInObject;
	Location = InLocation;
	Yaw = InYaw;
	bYaw = bInYaw;
	if (!PathManager || (bInObject && !InObject))
	{
		State = 1;
		bFinished = true;
		return;
	}
	LastChangeTime = PathManager->LastChangeTime;
	const bool bAggressive = Sosed->bAggressive;
	const FVector SosedLocation = Sosed->GetActorLocation();
	int32 Result;
	if (!bInObject)
	{
		FHNCell* From = PathManager->FindCell(SosedLocation, PathManager->characterCapsuleRadius);
		FHNCell* To = PathManager->FindCell(Location, PathManager->characterCapsuleRadius);
		if (!From || !To)
		{
			State = 1;
			bFinished = true;
			return;
		}
		Result = PathManager->FindPath(From, To, bAggressive, Path);
	}
	else
	{
		Result = PathManager->FindPathToObject(SosedLocation, Object, bAggressive, Path);
	}
	if (Result == 1)
	{
		FBehavior* Move;
		if (!bObject && !Object)
		{
			Move = new FBehSimpleMove(Sosed, Location, Path, 1);
		}
		else
		{
			Move = new FBehSimpleMove(Sosed, Object, Path, 1);
		}
		SetChild(Move);
		State = 4;
		return;
	}
	if (Result != 2)
	{
		State = 1;
		bFinished = true;
		return;
	}
	if (Path.Points.Num() < 1)
	{
		if (Path.Hindrances.Num() < 1)
		{
			State = 1;
			bFinished = true;
			return;
		}
		SetChild(new FBehHindrance(Sosed, Path.Hindrances[0].Object));
		State = 3;
		return;
	}
	if ((float)Path.Hindrances.Num() <= 0.f)
	{
		Timer = 0.2f;
		State = 5;
		return;
	}
	HindranceObject = Path.Hindrances[0].Object;
	AFlatDoor* Door = Cast<AFlatDoor>(HindranceObject);
	AFlatWindow* Window = Cast<AFlatWindow>(HindranceObject);
	const FVector LastPoint = Path.Points[Path.Points.Num() - 1].Location;
	if (!Door)
	{
		if (Window)
		{
			SetChild(new FBehCrashWindow(Sosed, Window, LastPoint));
			State = 3;
			return;
		}
		SetChild(new FBehSimpleMove(Sosed, LastPoint));
	}
	else
	{
		const bool bFront = Door->IsPointInFront(LastPoint);
		const FVector Side = Door->GetActionPointLocation(bFront ? 0 : 1);
		SetChild(new FBehSimpleMove(Sosed, Side));
	}
	State = 2;
}

// 0x13D5E0: at the end he faces the object (its use point's yaw + 90) or the given yaw; the path is searched again when
// an obstacle changed since it was planned, when walking failed and after a hindrance
void FBehComplexMove::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	bool bReplan = false;
	if (State == 4)
	{
		if (!Child || !Child->bFinished)
		{
			bReplan = PathManager->LastChangeTime != LastChangeTime && CanBeInterrupted();
		}
		else if (static_cast<FBehSimpleMove*>(Child)->State == 1)
		{
			bFinished = true;
			if (!bYaw)
			{
				if (Object)
				{
					const int32 Nearest = Object->GetNearestActionPoint(Sosed->GetActorLocation());
					Sosed->SetTargetYaw(GetActionPointYaw(Object, Nearest) + 90.f);
				}
			}
			else
			{
				Sosed->SetTargetYaw(Yaw);
			}
			State = 0;
		}
		else
		{
			bReplan = true;
		}
	}
	else if (State == 2)
	{
		if (Child && Child->bFinished)
		{
			if (HindranceObject && HindranceObject->IsA(AFlatDoor::StaticClass()))
			{
				AFlatDoor* Door = static_cast<AFlatDoor*>(HindranceObject);
				const bool bFront = Door->IsPointInFront(Path.Points[Path.Points.Num() - 1].Location);
				Sosed->SetTargetYaw(GetActionPointYaw(Door, bFront ? 0 : 1));
			}
			SetChild(new FBehHindrance(Sosed, HindranceObject));
			State = 3;
		}
		else
		{
			bReplan = PathManager->LastChangeTime != LastChangeTime && CanBeInterrupted();
		}
	}
	else if (State == 3)
	{
		bReplan = Child && Child->bFinished;
	}
	else if (State == 5)
	{
		Timer = Timer - DeltaSeconds;
		bReplan = Timer <= 0.f;
	}
	if (bReplan)
	{
		Plan(Object, bObject, Location, Yaw, bYaw);
	}
	if (Sosed->bDebugPath && PathManager)
	{
		DrawPath();
	}
}

// 0x1200B0: not while dealing with a hindrance
bool FBehComplexMove::CanBeInterrupted()
{
	if (Child && !Child->CanBeInterrupted())
	{
		return false;
	}
	return State != 3;
}

// 0x14A400: blue lines between the points, cyan window points, red other points and hindrances (with their names)
void FBehComplexMove::DrawPath()
{
	UWorld* World = PathManager->GetWorld();
	for (int32 i = 0; i < Path.Points.Num() - 1; i++)
	{
		DrawDebugLine(World, Path.Points[i].Location, Path.Points[i + 1].Location, FColor(0, 0, 255, 255), false, -1.f, 0, 2.f);
	}
	for (int32 i = 0; i < Path.Points.Num(); i++)
	{
		const FColor Color = Path.Points[i].Type == 2 ? FColor(0, 255, 255, 255) : FColor(255, 0, 0, 255);
		DrawDebugPoint(World, Path.Points[i].Location, 10.f, Color, false, -1.f, 0);
	}
	for (int32 i = 0; i < Path.Hindrances.Num(); i++)
	{
		DrawDebugPoint(World, Path.Hindrances[i].Location, 10.f, FColor(255, 0, 0, 255), false, -1.f, 0);
		AFlatObject* Hindrance = Path.Hindrances[i].Object;
		if (Hindrance)
		{
			DrawDebugString(World, Path.Hindrances[i].Location, Hindrance->GetName(), Hindrance, FColor(255, 255, 255, 255), 0.1f);
		}
	}
}

// ============================================================================================ FBehJump

// 0x104410: faces the target and computes the flight: up by Height (at least to the target), then down to the target
FBehJump::FBehJump(ASosed* InSosed, const FVector& InTarget, float InHeight)
	: FBehavior(InSosed, TEXT("Jump"))
	, State(0)
	, Height(InHeight)
	, Target(InTarget)
	, Start(FVector::ZeroVector)
	, VerticalSpeed(0.f)
	, HorizontalSpeed(0.f)
	, TotalTime(0.f)
	, Time(0.f)
	, Direction(FVector::ZeroVector)
{
	SetChild(new FBehAnim(Sosed, Sosed->animationJumpStart, 1, false));
	const FVector SosedLocation = Sosed->GetActorLocation();
	const FVector Facing = FVector(Target.X - SosedLocation.X, Target.Y - SosedLocation.Y, Target.Z - SosedLocation.Z).GetSafeNormal();
	const float FacingYaw = Facing.Rotation().Yaw;
	Sosed->TargetYaw = FacingYaw;
	Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
	float FallTime;
	const float Rise = (Sosed->GetActorLocation().Z + Height) - Target.Z;
	if (Rise <= 0.f)
	{
		FallTime = 0.f;
		Height = Target.Z - Sosed->GetActorLocation().Z;
	}
	else
	{
		FallTime = FMath::Pow((Rise * 2.f) / -Sosed->GetWorld()->GetGravityZ(), 0.5f);
	}
	const float RiseTime = FMath::Pow((Height * 2.f) / -Sosed->GetWorld()->GetGravityZ(), 0.5f);
	TotalTime = RiseTime + FallTime;
	VerticalSpeed = -(Sosed->GetWorld()->GetGravityZ() * RiseTime);
	const FVector From = Sosed->GetActorLocation();
	HorizontalSpeed = FMath::Sqrt((Target.Y - From.Y) * (Target.Y - From.Y) + (Target.X - From.X) * (Target.X - From.X)) / TotalTime;
	Start = Sosed->GetActorLocation();
	Time = 0.f;
	Direction = FVector(Target.X - From.X, Target.Y - From.Y, 0.f).GetSafeNormal();
}

// 0x10A6C0 (FUN_1401092B0)
FBehJump::~FBehJump()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x140300
void FBehJump::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		if (Child && Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationJumpLoop, -1, false));
			State = 1;
		}
	}
	else if (State == 2 && Child && Child->bFinished)
	{
		bFinished = true;
	}
	Time = DeltaSeconds + Time;
	if ((uint32)State < 2 && TotalTime - 0.1f <= Time)
	{
		State = 2;
		SetChild(new FBehAnim(Sosed, Sosed->animationJumpEnd, 1, false));
	}
	if (TotalTime <= Time)
	{
		Sosed->SetActorLocation(Target);
		bFinished = true;
		return;
	}
	const float T = Time;
	const float GravityZ = Sosed->GetWorld()->GetGravityZ();
	Sosed->SetActorLocation(FVector(HorizontalSpeed * Direction.X * T + Start.X, HorizontalSpeed * Direction.Y * T + Start.Y,
		(T * VerticalSpeed + Start.Z) - -GravityZ * 0.5f * T * T));
}

// ============================================================================================ FBehHindrance

// 0x103DE0
FBehHindrance::FBehHindrance(ASosed* InSosed, AFlatObject* InObject)
	: FBehavior(InSosed, TEXT("Hindrance"))
	, Object(nullptr)
	, Door(nullptr)
	, State(0)
	, Timer(0.f)
{
	Init(InObject);
}

// 0x1151B0: a chair locking a door that is not fully open is pushed away first; the door is opened with the animation
// for its type and the side he stands on
void FBehHindrance::Init(AFlatObject* InObject)
{
	Object = InObject;
	Door = Cast<AFlatDoor>(InObject);
	Timer = 0.3f;
	State = 0;
	if (!Door)
	{
		return;
	}
	AFlatChair* Chair = nullptr;
	for (int32 i = 0; i < Door->GetPartCount(); i++)
	{
		if (Door->PartState[i] != 4 && Door->linkLockChair)
		{
			Chair = Door->linkLockChair;
			break;
		}
	}
	if (Chair)
	{
		FBehavior* ChairHindrance = new FBehHindrance(Sosed, Chair);
		SetChild(nullptr);
		State = 2;
		Child = ChairHindrance;
		return;
	}
	const bool bFront = Door->IsPointInFront(Sosed->GetActorLocation());
	const uint8 Type = Door->doorType;
	UAnimationAsset* Anim;
	if (!bFront)
	{
		Anim = Type == 0 ? Sosed->animationDoorBackLeft : (Type == 1 ? Sosed->animationDoorBackRight : Sosed->animationDoorBackDouble);
	}
	else
	{
		Anim = Type == 0 ? Sosed->animationDoorFrontLeft : (Type == 1 ? Sosed->animationDoorFrontRight : Sosed->animationDoorFrontDouble);
	}
	FBehavior* Opening = new FBehAnim(Sosed, Anim, 1, true);
	SetChild(nullptr);
	State = 1;
	Timer = 0.5f;
	Child = Opening;
}

// 0x13F530: the door opens 0.5 seconds into the animation (dropping its buckets) and is remembered; any other object is
// dealt with after 0.3 seconds
void FBehHindrance::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 2)
	{
		if (Child && Child->bFinished)
		{
			Init(Object);
		}
		return;
	}
	if (State == 1)
	{
		if (Timer <= 0.f)
		{
			if (Child && Child->bFinished)
			{
				State = 0;
			}
			return;
		}
		Timer = Timer - DeltaSeconds;
		if (0.f < Timer)
		{
			return;
		}
		for (int32 i = 0; i < Door->GetPartCount(); i++)
		{
			if (2 < (uint32)(Door->PartState[i] - 3))
			{
				Door->OpenPart(i, true);
				DetachBucket(Door->linkDoorBucket1);
				DetachBucket(Door->linkDoorBucket2);
			}
		}
		Door->StorePlacement(1);
		Sosed->RememberDoor(Door);
		return;
	}
	if (State != 0)
	{
		return;
	}
	Timer = Timer - DeltaSeconds;
	bool bOpen = true;
	if (Door)
	{
		for (int32 i = 0; i < Door->GetPartCount(); i++)
		{
			if (Door->PartState[i] != 4)
			{
				bOpen = false;
				break;
			}
		}
	}
	if (!Door)
	{
		if (0.f < Timer)
		{
			return;
		}
	}
	else if (!bOpen)
	{
		return;
	}
	if (Door || !Object)
	{
		bFinished = true;
		return;
	}
	if (Object->FlatComponent->objectType != EFlatObjectType::FOT_Medium)
	{
		Object->RestorePlacement(0, false);
		bFinished = true;
		return;
	}
	if (Object->IsA(AFlatChair::StaticClass()))
	{
		Object->SetMode(EFlatObjectMode::FOM_Free);
	}
	const FVector Forward = Sosed->GetActorRotation().Vector().GetSafeNormal();
	const float Radius = Sosed->GetCapsuleComponent()->GetScaledCapsuleRadius();
	const float HalfHeight = Sosed->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector SosedLocation = Sosed->GetActorLocation();
	Object->SetActorLocation(FVector(SosedLocation.X + -Forward.X * Radius * 0.5f, SosedLocation.Y + -Forward.Y * Radius * 0.5f,
		SosedLocation.Z + HalfHeight + -Forward.Z * Radius * 0.5f));
	bFinished = true;
}

// ============================================================================================ FBehCrashWindow

// 0x101FB0: takes the nearest small or medium glass-breaking object in the left hand and goes to the window
FBehCrashWindow::FBehCrashWindow(ASosed* InSosed, AFlatWindow* InWindow, const FVector& InLocation)
	: FBehavior(InSosed, TEXT("CrashWindow"))
	, State(0)
	, Object(nullptr)
	, Window(InWindow)
	, Location(InLocation)
{
	float NearestDistance = -1.f;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Candidate = *It;
		if (!Candidate->IsActorInitialized() || !Candidate->crashGlass || 2 <= Candidate->FlatComponent->objectType)
		{
			continue;
		}
		const FVector SosedLocation = Sosed->GetActorLocation();
		const FVector CandidateLocation = Candidate->GetActorLocation();
		const float Distance = FMath::Sqrt((CandidateLocation.X - SosedLocation.X) * (CandidateLocation.X - SosedLocation.X)
			+ (CandidateLocation.Y - SosedLocation.Y) * (CandidateLocation.Y - SosedLocation.Y));
		if (!Object || Distance < NearestDistance)
		{
			Object = Candidate;
			NearestDistance = Distance;
		}
	}
	if (!Object)
	{
		bFinished = true;
		return;
	}
	Sosed->TakeLeft(Object);
	SetChild(new FBehComplexMove(Sosed, Location));
	State = 1;
}

// 0x13D890: throws the object at the window (silently: the crash does not alert him)
void FBehCrashWindow::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		if (Child && Child->bFinished)
		{
			Sosed->TakeLeft(Object);
			SetChild(new FBehComplexMove(Sosed, Location));
			State = 1;
		}
	}
	else if (State == 1)
	{
		if (Child && Child->bFinished)
		{
			Sosed->DropLeft(Object);
			Object->SetMode(EFlatObjectMode::FOM_Projectile);
			Object->SetActorLocation(Sosed->GetActorLocation());
			Window->bSilentCrash = true;
			const FVector From = Object->GetActorLocation();
			const FVector To = Window->GetActorLocation();
			const FVector Aim = FVector(To.X - From.X, To.Y - From.Y, To.Z - From.Z).GetSafeNormal();
			Object->ProjectileComponent->Velocity = FVector(Aim.X * 1000.f, Aim.Y * 1000.f, Aim.Z * 1000.f);
			SetChild(new FBehWait(Sosed, 0.5f));
			State = 2;
		}
	}
	else if (State == 2 && Child && Child->bFinished)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehLookAround

// 0x104C90
FBehLookAround::FBehLookAround(ASosed* InSosed, const FVector& InLocation, float InTime)
	: FBehavior(InSosed, TEXT("LookAround"))
	, State(0)
	, Time(InTime)
	, TurnTimer(0.f)
{
	SetChild(new FBehComplexMove(Sosed, InLocation));
}

// 0x104DD0
FBehLookAround::FBehLookAround(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("LookAround"))
	, State(1)
	, Time(InTime)
	, TurnTimer(0.f)
{
	const FRotator Current = Sosed->GetLookRotation();
	Sosed->LookAroundState++;
	Sosed->LookRotation = Current;
}

// 0x10A6F0 (also when the look around never started, as in the original)
FBehLookAround::~FBehLookAround()
{
	Sosed->LookAroundState--;
}

// 0x140500
void FBehLookAround::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (State == 0 && Child && Child->bFinished)
	{
		State = 1;
		const FRotator Current = Sosed->GetLookRotation();
		Sosed->LookAroundState++;
		Sosed->LookRotation = Current;
	}
	if (State == 1)
	{
		const float Remaining = Time - DeltaSeconds;
		TurnTimer = TurnTimer - DeltaSeconds;
		Time = Remaining;
		if (Remaining <= 0.f)
		{
			bFinished = true;
			return;
		}
		if (TurnTimer <= 0.f)
		{
			TurnTimer = 0.5f;
			Sosed->LookAroundState--;
			const float NewYaw = HN::RandomFloat(360.f);
			Sosed->LookAroundState++;
			Sosed->LookRotation = FRotator(0.f, NewYaw, 0.f);
		}
	}
}

// ============================================================================================ FBehAmbush

// 0x100170: to the first ambush marker, facing its way
FBehAmbush::FBehAmbush(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Ambush"))
	, State(0)
{
	for (TObjectIterator<AMarker> It; It; ++It)
	{
		AMarker* Marker = *It;
		if (!Marker->IsActorInitialized() || !Marker->ActorHasTag(FName(TEXT("ambush"))))
		{
			continue;
		}
		State = 0;
		const FRotator Rotation = Marker->GetActorRotation();
		SetChild(new FBehComplexMove(Sosed, Marker->GetActorLocation(), Rotation.Yaw));
		break;
	}
	if (!Child)
	{
		bFinished = true;
	}
}

// 0x13AFC0
void FBehAmbush::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		if (Child && Child->bFinished)
		{
			SetChild(new FBehWait(Sosed, 60.f));
			State = 1;
		}
	}
	else if (State == 1 && Child && Child->bFinished)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehAttack

// 0x1005A0
FBehAttack::FBehAttack(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Attack"))
	, State(0)
	, ChaseTimer(0.f)
	, LostTimer(0.f)
	, ThrowTimer(0.f)
{
	Sosed->PushSpeed(Sosed->runSpeed);
	ChaseTimer = 0.f;
	LostTimer = 0.f;
	State = 0;
	ThrowTimer = HN::RandomFloat(2.f) + 3.f;
	Sosed->DropLeft(nullptr);
	Sosed->DropRight(nullptr);
}

// 0x10A270
FBehAttack::~FBehAttack()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->PopSpeed();
	}
}

// 0x13B0E0: runs straight at the player when he can (else along the grid), goes to where he was last seen 1.5 seconds
// after losing him, looks around and hunts; within 1.2 m the player is caught; every 3-5 seconds a tomato (75%) or a
// mantrap is thrown at him
void FBehAttack::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	AHuman* Human = Sosed->Human;
	if (State == 0)
	{
		ChaseTimer = ChaseTimer - DeltaSeconds;
		if (!Child || Child->bFinished || (ChaseTimer <= 0.f && CanBeInterrupted()))
		{
			FBehavior* Chase = new FBehIntercept(Sosed);
			if (Chase->bFinished)
			{
				delete Chase;
				Chase = new FBehComplexMove(Sosed, (AActor*)Human);
			}
			SetChild(Chase);
			ChaseTimer = 0.5f;
		}
		if (Sosed->DetectionState == 2)
		{
			LostTimer = 0.f;
		}
		else
		{
			LostTimer = DeltaSeconds + LostTimer;
			if (1.5f <= LostTimer && CanBeInterrupted())
			{
				SetChild(new FBehComplexMove(Sosed, (AActor*)Human));
				State = 1;
			}
		}
	}
	else if (State == 1)
	{
		if (Sosed->DetectionState == 2)
		{
			ChaseTimer = 0.f;
			LostTimer = 0.f;
			State = 0;
		}
		else if (Child && Child->bFinished)
		{
			SetChild(new FBehLookAround(Sosed, 5.f));
			State = 2;
		}
	}
	else if (State == 2)
	{
		if (Sosed->DetectionState == 2)
		{
			ChaseTimer = 0.f;
			LostTimer = 0.f;
			State = 0;
		}
		else if (Child && Child->bFinished)
		{
			Sosed->StartHunt();
			return;
		}
	}
	if (State == 3 || !Human)
	{
		return;
	}
	if (FVector::Dist(Human->GetActorLocation(), Sosed->GetActorLocation()) <= 120.f)
	{
		State = 3;
		Human->Caught();
		const FVector Toward = (Human->GetActorLocation() - Sosed->GetActorLocation()).GetSafeNormal();
		const float FacingYaw = Toward.Rotation().Yaw;
		Sosed->TargetYaw = FacingYaw;
		Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
		SetChild(new FBehAnim(Sosed, Sosed->animationChoke, 1, false));
	}
	ThrowTimer = ThrowTimer - DeltaSeconds;
	if (0.f < ThrowTimer)
	{
		return;
	}
	ThrowTimer = HN::RandomFloat(2.f) + 3.f;
	const int32 Roll = FMath::Rand();
	ATrapper* Trapper = HN::FindTrapper();
	if (!Trapper)
	{
		return;
	}
	FActorSpawnParameters SpawnParameters;
	if (24 < Roll % 100)
	{
		AFlatTomato* Tomato = Trapper->tomatoClass
			? Cast<AFlatTomato>(Sosed->GetWorld()->SpawnActor(Trapper->tomatoClass, nullptr, nullptr, SpawnParameters)) : nullptr;
		if (!Tomato)
		{
			return;
		}
		Tomato->bPlacedByTrapper = true;
		Tomato->SetActorLocation(Sosed->GetHeadLocation());
		Tomato->SetMode(EFlatObjectMode::FOM_Projectile);
		const FVector From = Tomato->GetActorLocation();
		const float HumanHalfHeight = ScaledHalfHeight(Human);
		const FVector HumanLocation = Human->GetActorLocation();
		const FVector Aim = FVector(HumanLocation.X - From.X, HumanLocation.Y - From.Y,
			(HumanLocation.Z + HumanHalfHeight) - From.Z).GetSafeNormal();
		Tomato->ProjectileComponent->Velocity = FVector(Aim.X * 3000.f, Aim.Y * 3000.f, Aim.Z * 3000.f);
		return;
	}
	AFlatMantrap* Mantrap = Trapper->mantrapClass
		? Cast<AFlatMantrap>(Sosed->GetWorld()->SpawnActor(Trapper->mantrapClass, nullptr, nullptr, SpawnParameters)) : nullptr;
	if (!Mantrap)
	{
		return;
	}
	Mantrap->bPlacedByTrapper = true;
	Mantrap->SetActorLocation(Sosed->GetHeadLocation());
	Mantrap->SetByPlayer = 0;
	Mantrap->State = 0;
	Mantrap->StaticMeshComponent->SetStaticMesh(Mantrap->tmpActivatedStaticMesh);
	const FVector From = Mantrap->GetActorLocation();
	const float HumanHalfHeight = ScaledHalfHeight(Human);
	const FVector HumanLocation = Human->GetActorLocation();
	const FVector Aim = FVector(HumanLocation.X - From.X, HumanLocation.Y - From.Y,
		(HumanLocation.Z + HumanHalfHeight) - From.Z).GetSafeNormal();
	Mantrap->GetRootPrimitive()->SetPhysicsLinearVelocity(FVector(Aim.X * 3000.f, Aim.Y * 3000.f, Aim.Z * 3000.f));
	const FVector Toward = (Human->GetActorLocation() - Sosed->GetActorLocation()).GetSafeNormal();
	const FVector Spin = FRotator(0.f, 90.f, 0.f).RotateVector(Toward);
	Mantrap->GetRootPrimitive()->SetPhysicsAngularVelocity(FVector(Spin.X * 720.f, Spin.Y * 720.f, Spin.Z * 720.f));
}

// ============================================================================================ FBehCheckBed

// 0x100710
FBehCheckBed::FBehCheckBed(ASosed* InSosed, AFlatBed* InBed)
	: FBehavior(InSosed, TEXT("BehCheckBed"))
	, State(0)
	, Bed(InBed)
{
	SetChild(new FBehComplexMove(Sosed, (AFlatObject*)Bed));
	State = 0;
}

// 0x10A340 (FUN_140108CD0)
FBehCheckBed::~FBehCheckBed()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x13C290
void FBehCheckBed::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationBedLookStart, 1, false));
			State = 1;
		}
	}
	else if (State == 1)
	{
		if (Child->bFinished)
		{
			AHuman* Human = Sosed->Human;
			if (!Human || Human->HideBed != Bed)
			{
				SetChild(new FBehAnim(Sosed, Sosed->animationBedLook, 1, false));
				State = 2;
			}
			else
			{
				SetChild(new FBehAnim(Sosed, Sosed->animationBedLookTake, 1, false));
				State = 3;
				Human->Caught();
				const FVector Toward = (Human->GetActorLocation() - Sosed->GetActorLocation()).GetSafeNormal();
				Sosed->SetTargetYaw(Toward.Rotation().Yaw);
			}
		}
	}
	else if (State == 2 && Child->bFinished)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehCheckCupboard

// 0x100850
FBehCheckCupboard::FBehCheckCupboard(ASosed* InSosed, AFlatCupboard* InCupboard)
	: FBehavior(InSosed, TEXT("BehCheckCupboard"))
	, State(0)
	, Cupboard(InCupboard)
{
	SetChild(new FBehComplexMove(Sosed, (AFlatObject*)Cupboard));
	State = 0;
}

// 0x10A370 (FUN_140108D60)
FBehCheckCupboard::~FBehCheckCupboard()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x132240: the player hiding inside is caught
void FBehCheckCupboard::Catch()
{
	State = 2;
	AHuman* Human = Sosed->Human;
	Human->Caught();
	const FVector Toward = (Human->GetActorLocation() - Sosed->GetActorLocation()).GetSafeNormal();
	const float FacingYaw = Toward.Rotation().Yaw;
	Sosed->TargetYaw = FacingYaw;
	Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
	SetChild(new FBehAnim(Sosed, Sosed->animationChoke, 1, false));
}

// 0x13C6A0: opens the closed parts (with the double door animation) and looks inside
void FBehCheckCupboard::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!Cupboard)
	{
		return;
	}
	if (State == 0)
	{
		if (!Child || !Child->bFinished)
		{
			return;
		}
		bool bOpening = false;
		for (int32 i = 0; i < Cupboard->GetPartCount(); i++)
		{
			if (Cupboard->PartState[i] == 1)
			{
				Cupboard->PartState[i] = 2;
				bOpening = true;
			}
		}
		if (bOpening)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationDoorFrontDouble, 1, false));
			State = 1;
			return;
		}
	}
	else if (State == 1)
	{
		for (int32 i = 0; i < Cupboard->GetPartCount(); i++)
		{
			if (Cupboard->PartState[i] != 0)
			{
				return;
			}
		}
	}
	else
	{
		return;
	}
	if (Sosed->Human && Sosed->Human->HideCupboard == Cupboard)
	{
		Catch();
		return;
	}
	bFinished = true;
}

// ============================================================================================ FBehCheckExit

// 0x100990: to the first exit door (the last door looked at when none has the tag, as in the original)
FBehCheckExit::FBehCheckExit(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("CheckExit"))
	, State(0)
{
	AFlatHiDoor* Exit = nullptr;
	AFlatHiDoor* Last = nullptr;
	for (TObjectIterator<AFlatHiDoor> It; It; ++It)
	{
		Last = *It;
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("exit"))))
		{
			Exit = *It;
			break;
		}
	}
	if (!Exit)
	{
		Exit = Last;
	}
	if (!Exit)
	{
		bFinished = true;
		return;
	}
	SetChild(new FBehComplexMove(Sosed, (AFlatObject*)Exit));
	State = 0;
}

// 0x13C880: waits two seconds there and hunts when the exit door's keypad is open
void FBehCheckExit::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehWait(Sosed, 2.f));
			State = 1;
		}
	}
	else if (State == 1 && Child->bFinished)
	{
		bFinished = true;
		AFlatHiDoor* Exit = nullptr;
		for (TObjectIterator<AFlatHiDoor> It; It; ++It)
		{
			if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("exit"))))
			{
				Exit = *It;
				break;
			}
		}
		for (TObjectIterator<AFlatNumbers> It; It; ++It)
		{
			if (It->IsActorInitialized() && It->bOpened && It->LinkDoor == Exit)
			{
				Sosed->StartHunt();
				return;
			}
		}
	}
}

// ============================================================================================ FBehCleanFloor

// 0x100BB0
FBehCleanFloor::FBehCleanFloor(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("CleanFloor"))
	, State(0)
	, Bucket(nullptr)
	, Mop(nullptr)
	, RoomLocation(FVector::ZeroVector)
	, Count(0)
{
	TArray<AMarker*> Rooms;
	for (TObjectIterator<AMarker> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("room_center"))))
		{
			Rooms.Add(*It);
		}
	}
	if (0 < Rooms.Num())
	{
		RoomLocation = Rooms[FMath::Rand() % Rooms.Num()]->GetActorLocation();
		Bucket = HN::FindNearestFlatObjectWithTag(TEXT("bucket"), Sosed->GetActorLocation());
		Mop = HN::FindNearestFlatObjectWithTag(TEXT("mop"), Sosed->GetActorLocation());
		if (Bucket && Mop)
		{
			Init(Bucket, Mop, RoomLocation);
			return;
		}
	}
	bFinished = true;
}

// 0x101090
FBehCleanFloor::FBehCleanFloor(ASosed* InSosed, AFlatObject* InBucket, AFlatObject* InMop, const FVector& InRoomLocation)
	: FBehavior(InSosed, TEXT("CleanFloor"))
	, State(0)
	, Bucket(nullptr)
	, Mop(nullptr)
	, RoomLocation(FVector::ZeroVector)
	, Count(0)
{
	Init(InBucket, InMop, InRoomLocation);
}

// 0x10A3A0 (FUN_140108DF0)
FBehCleanFloor::~FBehCleanFloor()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x114930
void FBehCleanFloor::Init(AFlatObject* InBucket, AFlatObject* InMop, const FVector& InRoomLocation)
{
	Bucket = InBucket;
	Mop = InMop;
	RoomLocation = InRoomLocation;
	FBehavior* Move = new FBehComplexMove(Sosed, Bucket);
	SetChild(nullptr);
	State = 0;
	Child = Move;
}

// 0x13CB10: bucket in the left hand, mop in the right, three rounds of washing (2-4 strokes, then a step forward at 46
// units per second) in a random direction, and everything back to its place
void FBehCleanFloor::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0 && Child->bFinished)
	{
		Sosed->TakeLeft(Bucket);
		SetChild(new FBehComplexMove(Sosed, Mop));
		State = 1;
	}
	switch (State)
	{
	case 1:
		if (Child->bFinished)
		{
			Sosed->TakeRight(Mop);
			SetChild(new FBehComplexMove(Sosed, RoomLocation));
			State = 2;
		}
		return;
	case 2:
		if (Child->bFinished)
		{
			const float NewYaw = HN::RandomFloat(359.f);
			Sosed->TargetYaw = NewYaw;
			Sosed->SetActorRotation(FRotator(0.f, NewYaw, 0.f));
			SetChild(new FBehAnim(Sosed, Sosed->animationCleanFloorStart, 1, false));
			Count = 3;
			State = 3;
		}
		return;
	case 3:
		if (!Child->bFinished)
		{
			return;
		}
		State = 6;
		return;
	case 6:
		if (!Child->bFinished)
		{
			return;
		}
		SetChild(new FBehAnim(Sosed, Sosed->animationCleanFloorAction, FMath::Rand() % 3 + 2, false));
		State = 4;
		return;
	case 4:
		if (!Child->bFinished)
		{
			return;
		}
		SetChild(new FBehAnim(Sosed, Sosed->animationCleanFloorMove, 1, false));
		State = 5;
		return;
	case 5:
	{
		const FVector Forward = Sosed->GetActorRotation().Vector();
		const FVector SosedLocation = Sosed->GetActorLocation();
		Sosed->SetActorLocation(FVector(Forward.X * 46.f * DeltaSeconds + SosedLocation.X, Forward.Y * 46.f * DeltaSeconds + SosedLocation.Y,
			Forward.Z * 46.f * DeltaSeconds + SosedLocation.Z));
		if (!Child->bFinished)
		{
			return;
		}
		Count--;
		if (Count < 1)
		{
			Sosed->ResetAnimation();
			SetChild(new FBehComplexMove(Sosed, Mop->PlacementLocation[0]));
			State = 7;
			return;
		}
		State = 6;
		return;
	}
	case 7:
		if (!Child->bFinished)
		{
			return;
		}
		Sosed->DropRight(Mop);
		Mop->RestorePlacement(0, false);
		SetChild(new FBehComplexMove(Sosed, Bucket->PlacementLocation[0]));
		State = 8;
		return;
	case 8:
		if (!Child->bFinished)
		{
			return;
		}
		Sosed->DropLeft(Bucket);
		Bucket->RestorePlacement(0, false);
		bFinished = true;
		return;
	}
}

// ============================================================================================ FBehCleanPourFlowers

// 0x1011A0: a random flower, and the flowers within a meter of it; the random one is watered first
FBehCleanPourFlowers::FBehCleanPourFlowers(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("CleanPourFlowers"))
	, State(0)
	, WateringCan(nullptr)
{
	WateringCan = HN::FindNearestFlatObjectWithTag(TEXT("watering_can"), Sosed->GetActorLocation());
	TArray<AFlatObject*> AllFlowers;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("flower"))))
		{
			AllFlowers.Add(*It);
		}
	}
	if (!WateringCan || AllFlowers.Num() < 1)
	{
		bFinished = true;
		return;
	}
	AFlatObject* Chosen = AllFlowers[FMath::Rand() % AllFlowers.Num()];
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Other = *It;
		if (Other == Chosen || !Other->IsActorInitialized() || !Other->ActorHasTag(FName(TEXT("flower"))))
		{
			continue;
		}
		if (HN::Dist2D(Chosen->GetActorLocation(), Other->GetActorLocation()) < 100.f)
		{
			Flowers.Add(Other);
		}
	}
	Flowers.Add(Chosen);
	SetChild(new FBehComplexMove(Sosed, WateringCan));
	State = 0;
}

// 0x13D050
void FBehCleanPourFlowers::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0 && Child->bFinished)
	{
		Sosed->TakeRight(WateringCan);
		SetChild(new FBehComplexMove(Sosed, Flowers[Flowers.Num() - 1]));
		State = 1;
	}
	if (State == 1)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationPourFlower, 1, true));
			const FVector SosedLocation = Sosed->GetActorLocation();
			const FVector FlowerLocation = Flowers[Flowers.Num() - 1]->GetActorLocation();
			const float FacingYaw = FVector(FlowerLocation.X - SosedLocation.X, FlowerLocation.Y - SosedLocation.Y,
				FlowerLocation.Z - SosedLocation.Z).Rotation().Yaw;
			Sosed->TargetYaw = FacingYaw;
			Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
			Flowers.RemoveAt(Flowers.Num() - 1);
			State = 2;
		}
	}
	else if (State == 2)
	{
		if (Child->bFinished)
		{
			if (Flowers.Num() < 1)
			{
				SetChild(new FBehComplexMove(Sosed, WateringCan->PlacementLocation[0]));
				State = 3;
			}
			else
			{
				SetChild(new FBehComplexMove(Sosed, Flowers[Flowers.Num() - 1]));
				State = 1;
			}
		}
	}
	else if (State == 3 && Child->bFinished)
	{
		Sosed->DropRight(WateringCan);
		WateringCan->RestorePlacement(0, false);
		bFinished = true;
	}
}

// ============================================================================================ FBehCleanTomatoTrash

// 0x101850: he does not close doors behind him while cleaning
FBehCleanTomatoTrash::FBehCleanTomatoTrash(ASosed* InSosed, AFlatObject* InTrash)
	: FBehavior(InSosed, TEXT("CleanTomatoTrash"))
	, State(0)
	, Bucket(nullptr)
	, Trash(InTrash)
{
	Bucket = HN::FindNearestFlatObjectWithTag(TEXT("bucket"), Sosed->GetActorLocation());
	if (!Bucket)
	{
		bFinished = true;
		return;
	}
	SetChild(new FBehComplexMove(Sosed, Bucket));
	State = 0;
	Sosed->bDoorWatch = false;
}

// 0x13D420
void FBehCleanTomatoTrash::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			Sosed->TakeRight(Bucket);
			SetChild(new FBehComplexMove(Sosed, Trash));
			State = 1;
		}
	}
	else if (State == 1)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationCleaning, 6, true));
			State = 2;
		}
	}
	else if (State == 2)
	{
		if (Child->bFinished)
		{
			Trash->SetMode(EFlatObjectMode::FOM_Delete);
			SetChild(new FBehComplexMove(Sosed, Bucket->PlacementLocation[0]));
			State = 3;
			Sosed->bDoorWatch = true;
		}
	}
	else if (State == 3 && Child->bFinished)
	{
		Sosed->DropRight(Bucket);
		Bucket->RestorePlacement(0, false);
		bFinished = true;
	}
}

// ============================================================================================ FBehDream

// 0x102350: the giant (scale 11) stands outside the player's window; night falls on the dream lighting with its music
FBehDream::FBehDream(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Dream"))
	, State(0)
	, Window(nullptr)
{
	for (TObjectIterator<AFlatWindow> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("player_window"))))
		{
			Window = *It;
			break;
		}
	}
	Sosed->SetActorLocation(FVector(-261.f, 5101.f, 101.649994f));
	Sosed->TargetYaw = 90.f;
	Sosed->SetActorRotation(FRotator(0.f, 90.f, 0.f));
	Sosed->GetMesh()->SetRelativeScale3D(FVector(11.f, 11.f, 11.f));
	Sosed->GetCharacterMovement()->Deactivate();
	SetChild(new FBehAnim(Sosed, Sosed->animationDreamLookStart, -1, false));
	State = 0;
	if (Sosed->Human)
	{
		Sosed->Human->bCanSleep = false;
	}
	AModeGameplay* Mode = Cast<AModeGameplay>(Sosed->GetWorld()->GetAuthGameMode());
	if (Mode)
	{
		Mode->LightingIndex = 4;
		Mode->SetLighting(Mode->Lightings[4]);
	}
	AMusic* Music = HN::FindMusic();
	if (Music)
	{
		Music->PlayDream(Sosed->DreamSound);
	}
	HN::ApplyRoundTags(Sosed->Round);
}

// 0x10A4C0 (FUN_140108E80)
FBehDream::~FBehDream()
{
	if (Sosed->bTearingDown)
	{
		return;
	}
	if (Sosed->Human)
	{
		Sosed->Human->bCanSleep = true;
	}
	Sosed->ResetAnimation();
	Sosed->GetMesh()->SetRelativeScale3D(FVector(1.f, 1.f, 1.f));
	Sosed->GetCharacterMovement()->Activate(false);
	AMusic* Music = HN::FindMusic();
	if (Music)
	{
		Music->PlayDream(nullptr);
	}
}

// 0x13DCC0: when the player comes within 1.5 m of the window the giant looks in, opens the player's doors, searches,
// grabs through the window (crashing it) and the next day begins
void FBehDream::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	switch (State)
	{
	case 0:
	{
		AHuman* Human = Sosed->Human;
		if (!Human)
		{
			return;
		}
		if (150.f <= HN::Dist2D(LocationOf(Window), Human->GetActorLocation()))
		{
			return;
		}
		SetChild(new FBehAnim(Sosed, Sosed->animationDreamLook, 1, false));
		State = 1;
		return;
	}
	case 1:
		if (Sosed->GetMesh()->GetPosition() <= 2.5f)
		{
			return;
		}
		for (TObjectIterator<AFlatDoor> It; It; ++It)
		{
			AFlatDoor* PlayerDoor = *It;
			if (!PlayerDoor->IsActorInitialized() || !PlayerDoor->ActorHasTag(FName(TEXT("player_door"))))
			{
				continue;
			}
			for (int32 i = 0; i < PlayerDoor->GetPartCount(); i++)
			{
				PlayerDoor->OpenPart(i, false);
			}
		}
		State = 2;
		return;
	case 2:
		if (Child && Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationDreamSearch, 1, false));
			State = 3;
		}
		return;
	case 3:
		if (Child && Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationDreamGrab, 1, false));
			State = 4;
		}
		return;
	case 4:
		if (Sosed->GetMesh()->GetPosition() <= 1.f)
		{
			return;
		}
		if (Window)
		{
			Window->Crash(FVector(-1.f, 0.f, 0.f));
		}
		State = 5;
		return;
	case 5:
	{
		if (!Child || !Child->bFinished)
		{
			return;
		}
		bFinished = true;
		AModeGameplay* Mode = Cast<AModeGameplay>(Sosed->GetWorld()->GetAuthGameMode());
		if (Mode)
		{
			Mode->NextPhase();
		}
		return;
	}
	}
}

// ============================================================================================ FBehEat / FBehEnergy

// 0x1026B0
FBehEat::FBehEat(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Eat"))
{
	if (FMath::Rand() % 100 < 50)
	{
		SetChild(new FBehEatTost(Sosed));
	}
	else
	{
		SetChild(new FBehEatApple(Sosed));
	}
}

// 0x13E860
void FBehEat::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!bFinished && Child && Child->bFinished)
	{
		bFinished = true;
	}
}

// 0x1032D0
FBehEnergy::FBehEnergy(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Energy"))
{
	if (FMath::Rand() % 100 < 70)
	{
		SetChild(new FBehSleep(Sosed));
	}
	else
	{
		SetChild(new FBehRelaxation(Sosed));
	}
}

// 0x13E860
void FBehEnergy::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!bFinished && Child && Child->bFinished)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehEatApple

// 0x102810: the fridge nearest to him, the apple and the table nearest to the fridge, the chair nearest to the table
FBehEatApple::FBehEatApple(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("EatApple"))
	, State(0)
	, Fridge(nullptr)
	, Table(nullptr)
	, Chair(nullptr)
	, Apple(nullptr)
{
	Fridge = Cast<AFlatStand>(HN::FindNearestFlatObjectWithTag(TEXT("fridge"), Sosed->GetActorLocation()));
	Apple = HN::FindNearestFlatObjectWithTag(TEXT("apple"), LocationOf(Fridge));
	Table = HN::FindNearestFlatObjectWithTag(TEXT("table"), LocationOf(Fridge));
	Chair = HN::FindNearestFlatObjectWithTag(TEXT("chair"), LocationOf(Table));
	if (!Fridge || !Table || !Chair || !Apple)
	{
		bFinished = true;
		return;
	}
	SetChild(new FBehPrepareTable(Sosed, Table));
	State = 0;
}

// 0x10A4F0 (FUN_140108FD0)
FBehEatApple::~FBehEatApple()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x13E160: opens the fridge, takes the apple, closes the fridge, sits down at the table and eats it
void FBehEatApple::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	switch (State)
	{
	case 0:
		if (Child->bFinished)
		{
			SetChild(new FBehComplexMove(Sosed, (AFlatObject*)Fridge));
			State = 1;
		}
		return;
	case 1:
		if (!Child->bFinished)
		{
			return;
		}
		if (Fridge->PartState[0] == 1)
		{
			Fridge->PartState[0] = 2;
			State = 2;
			return;
		}
		SetChild(new FBehWait(Sosed, 1.f));
		State = 3;
		return;
	case 2:
		if (Fridge->PartState[0] == 0)
		{
			SetChild(new FBehWait(Sosed, 1.f));
			State = 3;
		}
		return;
	case 3:
		if (Child->bFinished)
		{
			Sosed->TakeRight(Apple);
			SetChild(new FBehWait(Sosed, 1.f));
			State = 4;
		}
		return;
	case 4:
		if (Child->bFinished)
		{
			if (Fridge->PartState[0] != 1)
			{
				Fridge->PartState[0] = 3;
			}
			State = 5;
		}
		return;
	case 5:
		if (Fridge->PartState[0] == 1)
		{
			SetChild(new FBehComplexMove(Sosed, Chair));
			State = 6;
		}
		return;
	case 6:
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
			State = 7;
		}
		return;
	case 7:
		if (Child->bFinished)
		{
			SetChild(new FBehWait(Sosed, 1.f));
			State = 8;
		}
		return;
	case 8:
		if (Child->bFinished)
		{
			Sosed->DropRight(Apple);
			Apple->RemoveObject();
			SetChild(new FBehWait(Sosed, 1.f));
			State = 9;
		}
		return;
	case 9:
		if (Child->bFinished)
		{
			bFinished = true;
		}
		return;
	}
}

// ============================================================================================ FBehEatTost

// 0x102D70: the table nearest to him, the toaster, chair and bread nearest to the table
FBehEatTost::FBehEatTost(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("EatTost"))
	, State(0)
	, Table(nullptr)
	, Toaster(nullptr)
	, Chair(nullptr)
	, Slice(nullptr)
	, Bread(nullptr)
{
	Table = HN::FindNearestFlatObjectWithTag(TEXT("table"), Sosed->GetActorLocation());
	Toaster = HN::FindNearestFlatObjectWithTag(TEXT("toster"), LocationOf(Table));
	Chair = HN::FindNearestFlatObjectWithTag(TEXT("chair"), LocationOf(Table));
	Bread = Cast<AFlatBread>(HN::FindNearestFlatObjectWithTag(TEXT("bread"), LocationOf(Table)));
	if (!Table || !Toaster || !Chair || !Bread)
	{
		bFinished = true;
		return;
	}
	SetChild(new FBehPrepareTable(Sosed, Table));
	State = 0;
}

// 0x10A520 (FUN_140109060)
FBehEatTost::~FBehEatTost()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x13E4E0: cuts a slice off the bread, toasts it for 10 seconds, sits down and eats it
void FBehEatTost::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 7)
	{
		bFinished = true;
		return;
	}
	if (!Child || !Child->bFinished)
	{
		return;
	}
	switch (State)
	{
	case 0:
		SetChild(new FBehComplexMove(Sosed, (AFlatObject*)Bread));
		State = 1;
		return;
	case 1:
	{
		FActorSpawnParameters SpawnParameters;
		Slice = Bread->breadSliceClass
			? Cast<AFlatObject>(Sosed->GetWorld()->SpawnActor(Bread->breadSliceClass, nullptr, nullptr, SpawnParameters)) : nullptr;
		if (Slice)
		{
			Sosed->TakeRight(Slice);
		}
		SetChild(new FBehComplexMove(Sosed, Toaster));
		State = 2;
		return;
	}
	case 2:
		SetChild(new FBehWait(Sosed, 10.f));
		State = 3;
		return;
	case 3:
		SetChild(new FBehComplexMove(Sosed, Chair));
		State = 4;
		return;
	case 4:
		SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
		State = 5;
		return;
	case 5:
		SetChild(new FBehWait(Sosed, 2.5f));
		State = 6;
		return;
	case 6:
		if (Slice)
		{
			Sosed->DropRight(Slice);
			Slice->RemoveObject();
		}
		SetChild(new FBehWait(Sosed, 2.5f));
		State = 7;
		return;
	}
}

// ============================================================================================ FBehFunJerks

// 0x103430: in the room nearest to him
FBehFunJerks::FBehFunJerks(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("FunJerks"))
	, State(0)
	, Time(0.f)
{
	const FVector Room = FindNearestRoomCenter(Sosed->GetActorLocation());
	Time = 0.f;
	SetChild(new FBehComplexMove(Sosed, Room));
	State = 0;
}

// 0x13E8A0: bends once and runs three times
void FBehFunJerks::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	const float Remaining = Time - DeltaSeconds;
	Time = Remaining;
	if (!Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationTraining1, 1, true));
	}
	else if (State == 1)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationTraining2, 3, true));
		State = 2;
		return;
	}
	else if (State == 2)
	{
		if (Remaining <= 0.f)
		{
			bFinished = true;
			return;
		}
		SetChild(new FBehAnim(Sosed, Sosed->animationTraining1, 1, true));
	}
	else
	{
		return;
	}
	State = 1;
}

// ============================================================================================ FBehFunListenRadio

// 0x1035E0
FBehFunListenRadio::FBehFunListenRadio(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("FunListenRadio"))
	, State(0)
	, Radio(nullptr)
	, Chair(nullptr)
	, Time(0.f)
{
	Init(10.f);
}

// 0x1036E0
FBehFunListenRadio::FBehFunListenRadio(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("FunListenRadio"))
	, State(0)
	, Radio(nullptr)
	, Chair(nullptr)
	, Time(0.f)
{
	Init(InTime);
}

// 0x10A550 (FUN_1401090F0)
FBehFunListenRadio::~FBehFunListenRadio()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x114E60: the radio nearest to him and the chair nearest to the radio
void FBehFunListenRadio::Init(float InTime)
{
	Time = InTime;
	Radio = HN::FindNearestFlatObjectWithTag(TEXT("radio"), Sosed->GetActorLocation());
	Chair = HN::FindNearestFlatObjectWithTag(TEXT("chair"), LocationOf(Radio));
	if (Chair && Radio)
	{
		SetChild(new FBehComplexMove(Sosed, Chair));
		State = 0;
		return;
	}
	bFinished = true;
}

// 0x13EA40
void FBehFunListenRadio::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (!Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		if (static_cast<FBehComplexMove*>(Child)->State == 0)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
			State = 1;
			return;
		}
	}
	else if (State == 1)
	{
		SetChild(new FBehWait(Sosed, Time));
		State = 2;
		return;
	}
	else if (State != 2)
	{
		return;
	}
	bFinished = true;
}

// ============================================================================================ FBehFunNewspaper

// 0x1037E0
FBehFunNewspaper::FBehFunNewspaper(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("FunNewspaper"))
	, State(0)
	, Chair(nullptr)
	, Time(10.f)
{
}

// 0x1038D0
FBehFunNewspaper::FBehFunNewspaper(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("FunNewspaper"))
	, State(0)
	, Chair(nullptr)
	, Time(InTime)
{
}

// 0x10A580 (FUN_140109180)
FBehFunNewspaper::~FBehFunNewspaper()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x13EB30: stands the nearest chair upright, sits on it and reads
void FBehFunNewspaper::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		Chair = HN::FindNearestFlatObjectWithTag(TEXT("chair"), Sosed->GetActorLocation());
		if (Chair)
		{
			SetChild(new FBehPrepareObject(Sosed, Chair));
			State = 1;
			return;
		}
		bFinished = true;
		return;
	}
	if (!Child || !Child->bFinished)
	{
		return;
	}
	switch (State)
	{
	case 1:
		SetChild(new FBehComplexMove(Sosed, Chair));
		State = 2;
		return;
	case 2:
		SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
		State = 3;
		return;
	case 3:
		SetChild(new FBehWait(Sosed, Time));
		State = 4;
		return;
	case 4:
		Chair->SetMode(EFlatObjectMode::FOM_Free);
		bFinished = true;
		return;
	}
}

// ============================================================================================ FBehFunWatchTV

// 0x1039D0: the TV nearest to him and the bed nearest to the TV
FBehFunWatchTV::FBehFunWatchTV(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("FunWatchTV"))
	, State(0)
	, TV(nullptr)
	, Bed(nullptr)
	, RandomTimer(0.f)
	, Time(0.f)
{
	AFlatTV* NearestTV = Cast<AFlatTV>(HN::FindNearestFlatObjectWithTag(TEXT("tv"), Sosed->GetActorLocation()));
	TV = NearestTV;
	AFlatObject* NearestBed = HN::FindNearestFlatObjectWithTag(TEXT("bed"), LocationOf(TV));
	Bed = NearestBed;
	Init(TV, Bed, 0.f);
}

// 0x103CC0
FBehFunWatchTV::FBehFunWatchTV(ASosed* InSosed, AFlatTV* InTV, AFlatObject* InBed, float InTime)
	: FBehavior(InSosed, TEXT("FunWatchTV"))
	, State(0)
	, TV(nullptr)
	, Bed(nullptr)
	, RandomTimer(0.f)
	, Time(0.f)
{
	Init(InTV, InBed, InTime);
}

// 0x10A5B0 (FUN_140109210)
FBehFunWatchTV::~FBehFunWatchTV()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x1150C0: a TV that is on already is watched at once
void FBehFunWatchTV::Init(AFlatTV* InTV, AFlatObject* InBed, float InTime)
{
	Time = InTime;
	Bed = InBed;
	TV = InTV;
	if (!InBed || !InTV)
	{
		bFinished = true;
		return;
	}
	if (!TV->bSwitchOn)
	{
		SetChild(new FBehComplexMove(Sosed, (AFlatObject*)TV));
		State = 0;
		return;
	}
	SetChild(new FBehComplexMove(Sosed, Bed));
	State = 2;
}

// 0x13EDF0: switches the TV on (silently for himself), sits on the bed, plays the three random animations every 3-5
// seconds until Time has passed, stands up and switches the TV off
void FBehFunWatchTV::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 4)
	{
		if (0.f < Time)
		{
			Time = Time - DeltaSeconds;
		}
		RandomTimer = RandomTimer - DeltaSeconds;
		if (0.f < RandomTimer || Anims.Num() < 1)
		{
			return;
		}
		const int32 Pick = FMath::Rand() % Anims.Num();
		const int32 Random = Anims[Pick];
		UAnimationAsset* Anim = Random == 0 ? Sosed->animationTVRandom1 : (Random == 1 ? Sosed->animationTVRandom2 : Sosed->animationTVRandom3);
		SetChild(new FBehAnim(Sosed, Anim, 1, false));
		State = 5;
		Anims.RemoveAt(Pick);
		return;
	}
	if (!Child || !Child->bFinished)
	{
		return;
	}
	switch (State)
	{
	case 0:
		SetChild(new FBehAnim(Sosed, Sosed->animationTVStart, 1, true));
		State = 1;
		return;
	case 1:
		TV->SetSwitchOn(true, true);
		SetChild(new FBehComplexMove(Sosed, Bed));
		State = 2;
		return;
	case 2:
		SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
		State = 3;
		return;
	case 3:
		SetChild(new FBehAnim(Sosed, Sosed->animationTVSit, -1, false));
		State = 4;
		RandomTimer = HN::RandomFloat(2.f) + 3.f;
		Anims.Add(0);
		Anims.Add(1);
		Anims.Add(2);
		return;
	case 5:
		if (Anims.Num() < 1 && Time <= 0.f)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationStandup, 1, true));
			State = 6;
			return;
		}
		if (Anims.Num() < 1)
		{
			Anims.Add(0);
			Anims.Add(1);
			Anims.Add(2);
		}
		SetChild(new FBehAnim(Sosed, Sosed->animationTVSit, -1, false));
		State = 4;
		RandomTimer = HN::RandomFloat(2.f) + 3.f;
		return;
	case 6:
		SetChild(new FBehComplexMove(Sosed, (AFlatObject*)TV));
		State = 7;
		return;
	case 7:
		SetChild(new FBehAnim(Sosed, Sosed->animationTVStart, 1, true));
		State = 8;
		return;
	case 8:
		TV->SetSwitchOn(false, true);
		bFinished = true;
		return;
	}
}

// ============================================================================================ FBehHunt

// 0x103EE0: one to three walks around the house
FBehHunt::FBehHunt(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Hunt"))
	, Trapper(nullptr)
	, Count(0)
	, MaxCount(0)
	, State(0)
{
	Sosed->PushSpeed(Sosed->warningSpeed);
	const int32 Roll = FMath::Rand();
	Count = 0;
	State = 0;
	MaxCount = Roll % 3 + 1;
	SetChild(new FBehSearchPatrul(Sosed));
	Sosed->DropLeft(nullptr);
	Sosed->DropRight(nullptr);
	Trapper = HN::FindTrapper();
}

// 0x10A5E0
FBehHunt::~FBehHunt()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->PopSpeed();
	}
}

// 0x13FAD0: patrol, walk around and ambush in turn; idle after the last ambush; attack on sight
void FBehHunt::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (Child && Child->bFinished)
	{
		SetChild(nullptr);
		if ((uint32)(State - 1) < 2)
		{
			State = 0;
			SetChild(new FBehSearchPatrul(Sosed));
		}
		else if (State == 0)
		{
			Count++;
			State = 3;
			SetChild(new FBehSearchPerambulation(Sosed));
		}
		else if (State == 3)
		{
			SetChild(new FBehAmbush(Sosed));
			State = 4;
		}
		else if (State == 4)
		{
			if (MaxCount <= Count)
			{
				Sosed->StartIdle();
				return;
			}
			State = 3;
			Count++;
			SetChild(new FBehSearchPerambulation(Sosed));
		}
	}
	if (Sosed->DetectionState == 2)
	{
		Sosed->StartAttack();
	}
}

// 0x1264A0: attacks when he sees the player; else switches a radio off or looks around where the noise was
void FBehHunt::OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	if (!NoiseChild(Category, Location, Source))
	{
		return;
	}
	if (0.f < Sosed->GetHumanVisibility(Sosed->Human, false))
	{
		Sosed->StartAttack();
		return;
	}
	FBehavior* Reaction;
	if (Source && Source->IsA(AFlatRadio::StaticClass()))
	{
		Reaction = new FBehInteractOff(Sosed, static_cast<AFlatObject*>(Source));
	}
	else
	{
		Reaction = new FBehLookAround(Sosed, Location, 5.f);
	}
	SetChild(nullptr);
	State = 2;
	Child = Reaction;
}

// 0x126B90: an object he sees slightly moved (patrolling or walking around) is checked
void FBehHunt::OnObjectMoved(AFlatObject* Object)
{
	if (!ObjectMovedChild(Object))
	{
		return;
	}
	if (Object->GetPlacementState(1) != 0 || (State != 0 && State != 3))
	{
		return;
	}
	if (Object->IsA(AFlatDoor::StaticClass()))
	{
		FBehavior* Reaction = new FBehReactionPassage(Sosed, static_cast<AFlatDoor*>(Object));
		SetChild(nullptr);
		Child = Reaction;
	}
	else if (Object->IsA(AFlatWindow::StaticClass()))
	{
		SetChild(new FBehReactionPassage(Sosed, static_cast<AFlatWindow*>(Object)));
	}
	else
	{
		SetChild(new FBehReactionPoint(Sosed, Object));
	}
	State = 1;
}

// ============================================================================================ FBehIdle

// 0x1040A0
FBehIdle::FBehIdle(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Idle"))
	, State(0)
	, Trapper(nullptr)
	, NoiseTimer(-1.f)
{
	Sosed->PushSpeed(Sosed->slowSpeed);
	SetChild(new FBehWait(Sosed, 1.f));
	State = 0;
	NoiseTimer = -1.f;
	Trapper = HN::FindTrapper();
}

// 0x10A650
FBehIdle::~FBehIdle()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->PopSpeed();
	}
}

// 0x13FC30: a random chore whenever the last one is done (once the grid is built)
void FBehIdle::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (!Child || Child->bFinished)
	{
		APathManager* PathManager = HN::FindPathManager();
		if (PathManager && 4 <= PathManager->BuildStep)
		{
			SetChild(nullptr);
			switch (FMath::Rand() % 9)
			{
			case 0: SetChild(new FBehEat(Sosed)); break;
			case 1: SetChild(new FBehWashBody(Sosed)); break;
			case 2: SetChild(new FBehEnergy(Sosed)); break;
			case 3: SetChild(new FBehCleanFloor(Sosed)); break;
			case 4: SetChild(new FBehCleanPourFlowers(Sosed)); break;
			case 5: SetChild(new FBehFunWatchTV(Sosed)); break;
			case 6: SetChild(new FBehFunListenRadio(Sosed)); break;
			case 7: SetChild(new FBehFunNewspaper(Sosed)); break;
			case 8: SetChild(new FBehFunJerks(Sosed)); break;
			}
			State = 1;
		}
	}
	if (0.f < NoiseTimer)
	{
		NoiseTimer = NoiseTimer - DeltaSeconds;
		if (NoiseTimer <= 0.f && Sosed->GetHumanVisibility(Sosed->Human, true) != 0.f)
		{
			Sosed->StartAttack();
			return;
		}
	}
	if (Sosed->DetectionState != 2)
	{
		return;
	}
	if (!Trapper || !Trapper->IsInsideHouseArea(LocationOf(Sosed->Human)))
	{
		return;
	}
	Sosed->StartAttack();
}

// 0x1265B0: attacks when he sees the player; a loud noise is checked, a dangerous one starts a hunt there
void FBehIdle::OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	if (!NoiseChild(Category, Location, Source))
	{
		return;
	}
	if (0.f < Sosed->GetHumanVisibility(Sosed->Human, true))
	{
		Sosed->StartAttack();
		return;
	}
	NoiseTimer = 1.f;
	if (Category == ESoundCategory::FSC_Loud)
	{
		FBehavior* Look = new FBehLookAround(Sosed, Location, 5.f);
		SetChild(nullptr);
		Child = Look;
		State = 3;
	}
	else if (Category == ESoundCategory::FSC_Danger)
	{
		ASosed* const Neighbor = Sosed;
		Neighbor->StartHunt();
		Neighbor->Root->SetChild(new FBehLookAround(Neighbor, Location, 5.f));
		static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
	}
}

// 0x126D30: special objects (fridge, cupboards, doors a chair can lock, mechanics) moved away start a hunt at once; tomato
// trash is cleaned up; every other object moved away raises his suspicion until he hunts
void FBehIdle::OnObjectMoved(AFlatObject* Object)
{
	if (!ObjectMovedChild(Object))
	{
		return;
	}
	if (Object->GetPlacementState(1) < 0)
	{
		const bool bSpecial = Object->ActorHasTag(FName(TEXT("fridge"))) || Object->IsA(AFlatCupboard::StaticClass())
			|| (Object->IsA(AFlatDoor::StaticClass()) && static_cast<AFlatDoor*>(Object)->bCanBeChaired)
			|| Object->IsA(AFlatMechanic::StaticClass());
		if (bSpecial)
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor(0, 255, 0, 255), FString(TEXT("Hunt by special object: ")) + Object->GetName());
			}
			ASosed* const Neighbor = Sosed;
			Neighbor->StartHunt();
			FBehavior* Reaction;
			if (Object->IsA(AFlatDoor::StaticClass()))
			{
				Reaction = new FBehReactionPassage(Neighbor, static_cast<AFlatDoor*>(Object));
			}
			else
			{
				Reaction = new FBehReactionPoint(Neighbor, Object);
			}
			Neighbor->Root->SetChild(Reaction);
			static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
			return;
		}
	}
	if (Object->ActorHasTag(FName(TEXT("tomato_trash"))))
	{
		FBehavior* Clean = new FBehCleanTomatoTrash(Sosed, Object);
		SetChild(nullptr);
		Child = Clean;
		return;
	}
	if (1 < (uint8)(Object->mode.GetValue() - 3) && Object->GetPlacementState(1) < 0)
	{
		Sosed->Suspicion = Sosed->Suspicion + 0.05f;
		if (1.f <= Sosed->Suspicion)
		{
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor(0, 255, 0, 255), FString(TEXT("Hunt by stimul limit")));
			}
			ASosed* const Neighbor = Sosed;
			Neighbor->StartHunt();
			FBehavior* Reaction;
			if (Object->IsA(AFlatDoor::StaticClass()))
			{
				Reaction = new FBehReactionPassage(Neighbor, static_cast<AFlatDoor*>(Object));
			}
			else if (Object->IsA(AFlatWindow::StaticClass()))
			{
				Reaction = new FBehReactionPassage(Neighbor, static_cast<AFlatWindow*>(Object));
			}
			else
			{
				Reaction = new FBehReactionPoint(Neighbor, Object);
			}
			Neighbor->Root->SetChild(Reaction);
			static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
			return;
		}
		Object->StorePlacement(1);
	}
}

// ============================================================================================ FBehInteractOff

// 0x1041F0
FBehInteractOff::FBehInteractOff(ASosed* InSosed, AFlatObject* InObject)
	: FBehavior(InSosed, TEXT("InteractOff"))
	, Object(InObject)
{
	SetChild(new FBehComplexMove(Sosed, Object));
}

// 0x13FF30
void FBehInteractOff::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (!bFinished && Child && Child->bFinished)
	{
		SetInteractiveActive(Object, false);
		bFinished = true;
	}
}

// ============================================================================================ FBehIntercept

// 0x104320
FBehIntercept::FBehIntercept(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Intercept"))
	, PathManager(nullptr)
{
	PathManager = HN::FindPathManager();
	if (!CanIntercept())
	{
		bFinished = true;
	}
}

// 0x1117D0
bool FBehIntercept::CanIntercept()
{
	if (!Sosed->Human)
	{
		return false;
	}
	FHitResult Hit(1.f);
	const FVector SosedLocation = Sosed->GetActorLocation();
	const FVector Start(SosedLocation.X, SosedLocation.Y, SosedLocation.Z - ScaledHalfHeight(Sosed) * 0.5f);
	const FVector End = GetInterceptPoint();
	if (Sosed->GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_FlatObject, FCollisionQueryParams::DefaultQueryParam,
		FCollisionResponseParams::DefaultResponseParam))
	{
		return false;
	}
	if (!PathManager)
	{
		return false;
	}
	const FIntVector Index = PathManager->GetGroundIndex(GetInterceptPoint());
	return PathManager->HasCell(Index);
}

// 0x11ABF0
FVector FBehIntercept::GetInterceptPoint()
{
	AHuman* Human = Sosed->Human;
	const float HalfHeight = ScaledHalfHeight(Human);
	const FVector HumanLocation = Human->GetActorLocation();
	return FVector(HumanLocation.X, HumanLocation.Y, HumanLocation.Z - HalfHeight * 0.5f);
}

// 0x13FF80
void FBehIntercept::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (!CanIntercept())
	{
		bFinished = true;
		return;
	}
	const float Step = DeltaSeconds * Sosed->GetCharacterMovement()->MaxWalkSpeed;
	const FVector SosedLocation = Sosed->GetActorLocation();
	const FVector Point = GetInterceptPoint();
	const FVector Toward = FVector(Point.X - SosedLocation.X, Point.Y - SosedLocation.Y, Point.Z - SosedLocation.Z).GetSafeNormal();
	const float FacingYaw = Toward.Rotation().Yaw;
	Sosed->TargetYaw = FacingYaw;
	Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
	const FVector Current = Sosed->GetActorLocation();
	Sosed->SetActorLocation(FVector(Current.X + Toward.X * Step, Current.Y + Toward.Y * Step, Current.Z + Toward.Z * Step));
}

// ============================================================================================ FBehMantrap

// 0x104F10
FBehMantrap::FBehMantrap(ASosed* InSosed, AFlatMantrap* InMantrap)
	: FBehavior(InSosed, TEXT("Mantrap"))
	, Mantrap(InMantrap)
{
	SetChild(new FBehAnim(Sosed, Sosed->animationMantrap, 1, true));
}

// 0x140610: the trap opens again (deactivated) and he hunts
void FBehMantrap::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (Child && Child->bFinished)
	{
		if (Mantrap)
		{
			Mantrap->State = 1;
			Mantrap->StaticMeshComponent->SetStaticMesh(Mantrap->deactivatedStaticMesh);
		}
		Sosed->StartHunt();
	}
}

// ============================================================================================ FBehMoveObject

// 0x105050
FBehMoveObject::FBehMoveObject(ASosed* InSosed, AFlatObject* InObject, const FVector& InLocation)
	: FBehavior(InSosed, TEXT("MoveObject"))
	, State(0)
	, Object(InObject)
	, Location(InLocation)
{
	SetChild(new FBehComplexMove(Sosed, Object));
}

// 0x140680
void FBehMoveObject::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			Sosed->TakeLeft(Object);
			SetChild(new FBehComplexMove(Sosed, Location));
			State = 1;
		}
	}
	else if (State == 1 && Child->bFinished)
	{
		Sosed->DropLeft(Object);
		bFinished = true;
	}
}

// ============================================================================================ FBehPrepareObject

// 0x1051A0
FBehPrepareObject::FBehPrepareObject(ASosed* InSosed, AFlatObject* InObject)
	: FBehavior(InSosed, TEXT("PrepareObject"))
	, Object(InObject)
{
	SetChild(new FBehComplexMove(Sosed, Object));
}

// 0x140750: stands the object upright, its bottom kept at the same height
void FBehPrepareObject::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Object || !Child || !Child->bFinished)
	{
		return;
	}
	const FRotator Rotation = Object->GetActorRotation();
	FVector Location = Object->GetActorLocation();
	UPrimitiveComponent* Primitive = Object->GetRootPrimitive();
	const float OriginZ = Primitive->Bounds.Origin.Z;
	const float ExtentZ = Primitive->Bounds.BoxExtent.Z;
	Object->SetActorRotation(FRotator(0.f, Rotation.Yaw, 0.f));
	Object->GetRootPrimitive()->UpdateBounds();
	Primitive = Object->GetRootPrimitive();
	Location.Z = Location.Z + ((OriginZ - ExtentZ) - (Primitive->Bounds.Origin.Z - Primitive->Bounds.BoxExtent.Z));
	Object->SetActorLocation(Location);
	bFinished = true;
}

// ============================================================================================ FBehPrepareTable

// 0x1052D0
FBehPrepareTable::FBehPrepareTable(ASosed* InSosed, AFlatObject* InTable)
	: FBehavior(InSosed, TEXT("PrepareTable"))
	, State(0)
	, Table(InTable)
	, Chair(nullptr)
{
}

// 0x140910: the chair nearest to the table goes back to where he last saw it
void FBehPrepareTable::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		Chair = HN::FindNearestFlatObjectWithTag(TEXT("chair"), LocationOf(Table));
		if (Table && Chair)
		{
			SetChild(new FBehComplexMove(Sosed, Chair));
			State = 1;
			return;
		}
		bFinished = true;
		return;
	}
	if (!Child || !Child->bFinished)
	{
		return;
	}
	if (State == 1)
	{
		Sosed->TakeRight(Chair);
		SetChild(new FBehComplexMove(Sosed, Chair->PlacementLocation[1]));
		State = 2;
	}
	else if (State == 2)
	{
		Sosed->DropRight(Chair);
		Chair->RestorePlacement(1, false);
		bFinished = true;
	}
}

// ============================================================================================ FBehReactionPassage

// 0x1053D0: to the nearer side of the door (a meter off its center), facing away; then through to the far side
FBehReactionPassage::FBehReactionPassage(ASosed* InSosed, AFlatDoor* InDoor)
	: FBehavior(InSosed, TEXT("BehReactionPassage"))
	, State(0)
	, Target(FVector::ZeroVector)
	, Yaw(0.f)
{
	Sosed->PushSpeed(Sosed->runSpeed);
	InDoor->StorePlacement(1);
	const FVector OpenDirection = InDoor->GetOpenDirection();
	const FVector Center = GetDoorCenter(InDoor);
	FVector Near(OpenDirection.X * 100.f + Center.X, OpenDirection.Y * 100.f + Center.Y, OpenDirection.Z * 100.f + Center.Z);
	const FVector Offset(OpenDirection.X * 100.f, OpenDirection.Y * 100.f, OpenDirection.Z * 100.f);
	Target = FVector(Center.X - Offset.X, Center.Y - Offset.Y, Center.Z - Offset.Z);
	const FVector SosedLocation = Sosed->GetActorLocation();
	const bool bNearFirst = HN::Dist2D(SosedLocation, Near) <= HN::Dist2D(SosedLocation, Target);
	float NearYaw;
	if (bNearFirst)
	{
		Yaw = (-OpenDirection).Rotation().Yaw;
		NearYaw = OpenDirection.Rotation().Yaw;
	}
	else
	{
		Swap(Near, Target);
		Yaw = OpenDirection.Rotation().Yaw;
		NearYaw = (-OpenDirection).Rotation().Yaw;
	}
	SetChild(new FBehComplexMove(Sosed, Near, NearYaw));
	State = 0;
}

// 0x105830: the same for a window, two meters to each side
FBehReactionPassage::FBehReactionPassage(ASosed* InSosed, AFlatWindow* InWindow)
	: FBehavior(InSosed, TEXT("BehReactionPassage"))
	, State(0)
	, Target(FVector::ZeroVector)
	, Yaw(0.f)
{
	Sosed->PushSpeed(Sosed->runSpeed);
	InWindow->StorePlacement(1);
	FRotator Rotation = InWindow->GetActorRotation();
	Rotation.Yaw = Rotation.Yaw + 90.f;
	const FVector Side = Rotation.Vector();
	const FVector Center = GetWindowCenter(InWindow);
	FVector Near(Side.X * 200.f + Center.X, Side.Y * 200.f + Center.Y, Side.Z * 200.f + Center.Z);
	const FVector Offset(Side.X * 200.f, Side.Y * 200.f, Side.Z * 200.f);
	Target = FVector(Center.X - Offset.X, Center.Y - Offset.Y, Center.Z - Offset.Z);
	const FVector SosedLocation = Sosed->GetActorLocation();
	const float WindowYaw = InWindow->GetActorRotation().Yaw;
	float NearYaw;
	if (HN::Dist2D(SosedLocation, Near) <= HN::Dist2D(SosedLocation, Target))
	{
		Yaw = WindowYaw - 90.f;
		NearYaw = WindowYaw + 90.f;
	}
	else
	{
		Swap(Near, Target);
		Yaw = WindowYaw + 90.f;
		NearYaw = WindowYaw - 90.f;
	}
	SetChild(new FBehComplexMove(Sosed, Near, NearYaw));
	State = 0;
}

// 0x10A760
FBehReactionPassage::~FBehReactionPassage()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->PopSpeed();
	}
}

// 0x140B70
void FBehReactionPassage::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		SetChild(new FBehLookAround(Sosed, 1.f));
		State = 1;
	}
	else if (State == 1)
	{
		SetChild(new FBehComplexMove(Sosed, Target, Yaw));
		State = 2;
	}
	else if (State == 2)
	{
		SetChild(new FBehLookAround(Sosed, 1.f));
		State = 3;
	}
	else if (State == 3)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehReactionPoint

// 0x105DE0
FBehReactionPoint::FBehReactionPoint(ASosed* InSosed, AFlatObject* InObject)
	: FBehavior(InSosed, TEXT("BehReactionPoint"))
	, State(0)
{
	InObject->StorePlacement(1);
	Init(InObject->GetActorLocation());
}

// 0x10A7D0
FBehReactionPoint::~FBehReactionPoint()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->PopSpeed();
	}
}

// 0x115470: the spot nearest to the object and every spot within 5 m of it, most likely first; he runs
void FBehReactionPoint::Init(const FVector& Location)
{
	ATrapper* Trapper = HN::FindTrapper();
	if (Trapper)
	{
		TArray<FTrapperEntry>& Entries = Trapper->Entries;
		FTrapperEntry* Nearest = nullptr;
		float NearestDistance = 0.f;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			const float Distance = FMath::Sqrt((Entries[i].Location.Y - Location.Y) * (Entries[i].Location.Y - Location.Y)
				+ (Entries[i].Location.X - Location.X) * (Entries[i].Location.X - Location.X));
			if (!Nearest || Distance < NearestDistance)
			{
				Nearest = &Entries[i];
				NearestDistance = Distance;
			}
		}
		TArray<FTrapperEntry*> Candidates;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (HN::Dist2D(Entries[i].Location, Nearest->Location) < 500.f)
			{
				Candidates.Add(&Entries[i]);
			}
		}
		while (0 < Candidates.Num())
		{
			int32 Best = -1;
			float BestProbability = 0.f;
			for (int32 i = 0; i < Candidates.Num(); i++)
			{
				if (Best < 0 || BestProbability < Candidates[i]->Probability)
				{
					BestProbability = Candidates[i]->Probability;
					Best = i;
				}
			}
			Points.Add(Candidates[Best]);
			Candidates.RemoveAt(Best);
		}
	}
	Sosed->PushSpeed(Sosed->runSpeed);
	NextSearchPoint();
}

// 0x146960
void FBehReactionPoint::NextSearchPoint()
{
	if (Points.Num() < 1)
	{
		bFinished = true;
		return;
	}
	State = StartSearchPoint(this, Sosed, Points[0]);
	Points.RemoveAt(0);
}

// 0x140CE0: arrived at a spot he faces the nearest room center and looks around for a second
void FBehReactionPoint::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		const FVector SosedLocation = Sosed->GetActorLocation();
		const FVector Room = FindNearestRoomCenter(Sosed->GetActorLocation());
		const float FacingYaw = FVector(Room.X - SosedLocation.X, Room.Y - SosedLocation.Y, Room.Z - SosedLocation.Z).Rotation().Yaw;
		Sosed->TargetYaw = FacingYaw;
		Sosed->SetActorRotation(FRotator(0.f, FacingYaw, 0.f));
		SetChild(new FBehLookAround(Sosed, 1.f));
		State = 1;
	}
	else if (State == 1)
	{
		if (0 < Points.Num())
		{
			NextSearchPoint();
			return;
		}
		bFinished = true;
	}
}

// ============================================================================================ FBehRelaxation

// 0x105F70
FBehRelaxation::FBehRelaxation(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Relaxation"))
	, State(0)
	, Target(nullptr)
	, Time(0.f)
{
	Init(10.f);
}

// 0x106070
FBehRelaxation::FBehRelaxation(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("Relaxation"))
	, State(0)
	, Target(nullptr)
	, Time(0.f)
{
	Init(InTime);
}

// 0x115890: the bed nearest to him
void FBehRelaxation::Init(float InTime)
{
	Time = InTime;
	Target = HN::FindNearestFlatObjectWithTag(TEXT("bed"), Sosed->GetActorLocation());
	if (Target)
	{
		SetChild(new FBehComplexMove(Sosed, Target));
		State = 0;
		return;
	}
	bFinished = true;
}

// 0x140F40
void FBehRelaxation::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationSitdown, 1, false));
		State = 1;
	}
	else if (State == 1)
	{
		SetChild(new FBehWait(Sosed, Time));
		State = 2;
	}
	else if (State == 2)
	{
		Target->SetMode(EFlatObjectMode::FOM_Free);
		Sosed->ResetAnimation();
		bFinished = true;
	}
}

// ============================================================================================ FBehRepairCar

// 0x106170: the car nearest to him
FBehRepairCar::FBehRepairCar(ASosed* InSosed, float InTime)
	: FBehavior(InSosed, TEXT("RepairCar"))
	, State(0)
	, Car(nullptr)
	, Time(InTime)
{
	Car = HN::FindNearestFlatObjectWithTag(TEXT("car"), Sosed->GetActorLocation());
	SetChild(new FBehComplexMove(Sosed, Car));
	State = 0;
}

// 0x10A850 (FUN_140109340)
FBehRepairCar::~FBehRepairCar()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
}

// 0x141070
void FBehRepairCar::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationCarStart, 1, false));
			State = 1;
		}
	}
	else if (State == 1)
	{
		if (Child->bFinished)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationCarLoop, -1, false));
			State = 2;
		}
	}
	else if (State == 2)
	{
		Time = Time - DeltaSeconds;
		if (Time <= 0.f)
		{
			SetChild(new FBehAnim(Sosed, Sosed->animationCarEnd, 1, false));
			State = 3;
		}
	}
	else if (State == 3 && Child->bFinished)
	{
		bFinished = true;
	}
}

// ============================================================================================ FBehRound0

// 0x106390: next to the exit at night
FBehRound0::FBehRound0(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Round0"))
	, State(0)
	, ExitDoor(nullptr)
{
	Sosed->SetActorLocation(FVector(370.f, -183.f, 185.f));
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Object = *It;
		if (Object->IsActorInitialized() && Object->IsA(AFlatDoor::StaticClass()) && Object->ActorHasTag(FName(TEXT("exit"))))
		{
			ExitDoor = static_cast<AFlatDoor*>(Object);
		}
	}
	SetChild(new FBehWait(Sosed, 1.f));
	State = 0;
	AModeGameplay* Mode = Cast<AModeGameplay>(Sosed->GetWorld()->GetAuthGameMode());
	if (Mode)
	{
		Mode->LightingIndex = 0;
		Mode->SetLighting(Mode->Lightings[0]);
	}
}

// 0x141220: when the player comes within 2 m of the exit door the Neighbor appears behind him (where the player does not
// look) and attacks; the intro is over
void FBehRound0::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (State == 0)
	{
		if (Child && Child->bFinished)
		{
			HN::ApplyRoundTags(Sosed->Round);
			State = 1;
		}
		return;
	}
	if (State != 1 || !Sosed->Human || !ExitDoor)
	{
		return;
	}
	if (HN::Dist2D(ExitDoor->GetActorLocation(), Sosed->Human->GetActorLocation()) < 200.f)
	{
		const FVector Appear(385.f, 673.f, 185.f);
		if (!Sosed->Human->CanSeeLocation(Appear))
		{
			Sosed->bIntroDone = true;
			Sosed->SetActorLocation(Appear);
			Sosed->StartAttack();
		}
	}
}

// ============================================================================================ FBehRoundBase

FBehRoundBase::FBehRoundBase(ASosed* InSosed, const TCHAR* InName)
	: FBehavior(InSosed, InName)
	, BaseTrapper(nullptr)
	, BaseNoiseTimer(0.f)
{
	BaseTrapper = HN::FindTrapper();
}

// 0x13C160 (both rounds override it)
void FBehRoundBase::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	if (0.f < BaseNoiseTimer)
	{
		BaseNoiseTimer = BaseNoiseTimer - DeltaSeconds;
		if (BaseNoiseTimer <= 0.f && Sosed->GetHumanVisibility(Sosed->Human, true) != 0.f)
		{
			Sosed->StartAttack();
			return;
		}
	}
	if (Sosed->DetectionState != 2)
	{
		return;
	}
	if (!BaseTrapper || !BaseTrapper->IsInsideHouseArea(LocationOf(Sosed->Human)))
	{
		return;
	}
	Sosed->StartAttack();
}

// ============================================================================================ FBehRound1

// 0x106650
FBehRound1::FBehRound1(ASosed* InSosed)
	: FBehRoundBase(InSosed, TEXT("Round1"))
	, State(0)
	, Trapper(nullptr)
	, NoiseTimer(0.f)
	, bBackdoor(false)
	, bTakeTool(false)
	, bTakeUltraviolet(false)
	, TomatoTimer(0.f)
	, Elapsed(0.f)
	, UltravioletTimer(-1.f)
{
	Trapper = HN::FindTrapper();
	Sosed->SetActorLocation(FVector(385.f, 673.f, 185.f));
	SetChild(new FBehWait(Sosed, 1.f));
	State = 0;
}

// 0x149EA0
void FBehRound1::StartWatchTV()
{
	AFlatObject* Bed = nullptr;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("round1_bed"))))
		{
			Bed = *It;
		}
	}
	AFlatTV* TV = nullptr;
	for (TObjectIterator<AFlatTV> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(FName(TEXT("round1_tv"))))
		{
			TV = *It;
		}
	}
	SetChild(nullptr);
	SetChild(new FBehFunWatchTV(Sosed, TV, Bed, 60.f));
	State = 1;
	TomatoTimer = 1.f;
}

// 0x141440: watches TV and in between does one of his chores (more of them once the player used the back door or took
// the tool; only rest after five minutes); cleans up tomato trash he sees; checks the chairs room 10 seconds after the
// ultraviolet lamp was taken
void FBehRound1::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	Elapsed = DeltaSeconds + Elapsed;
	if (0.f < UltravioletTimer)
	{
		UltravioletTimer = UltravioletTimer - DeltaSeconds;
		if (UltravioletTimer <= 0.f)
		{
			FBehavior* Look = new FBehLookAround(Sosed, HN::FindRoomLocation(TEXT("chairsroom")), 5.f);
			SetChild(nullptr);
			Child = Look;
			State = 5;
		}
	}
	if (State == 0)
	{
		if (Child && Child->bFinished)
		{
			HN::ApplyRoundTags(Sosed->Round);
			StartWatchTV();
		}
	}
	else if (State == 1)
	{
		if (Child && !Child->bFinished)
		{
			TomatoTimer = TomatoTimer - DeltaSeconds;
			if (TomatoTimer <= 0.f)
			{
				TomatoTimer = 1.f;
				for (TObjectIterator<AFlatTomato> It; It; ++It)
				{
					AFlatTomato* Tomato = *It;
					if (!Tomato->IsActorInitialized() || !Tomato->bTrash || !Sosed->CanSeeObject(Tomato, true))
					{
						continue;
					}
					SetChild(nullptr);
					SetChild(new FBehCleanTomatoTrash(Sosed, Tomato));
					State = 3;
					break;
				}
			}
		}
		else
		{
			State = 5;
			if (300.f <= Elapsed)
			{
				const int32 Roll = FMath::Rand() % 3;
				if (Roll == 0)
				{
					SetChild(new FBehFunListenRadio(Sosed, 60.f));
				}
				else if (Roll == 1)
				{
					SetChild(new FBehRelaxation(Sosed, 10.f));
				}
				else
				{
					SetChild(new FBehFunNewspaper(Sosed, 60.f));
				}
			}
			else
			{
				TArray<int32> Options;
				Options.Add(0);
				Options.Add(1);
				Options.Add(2);
				if (bBackdoor)
				{
					Options.Add(3);
					Options.Add(4);
				}
				else if (bTakeTool)
				{
					Options.Add(5);
					Options.Add(6);
					Options.Add(7);
				}
				switch (Options[FMath::Rand() % Options.Num()])
				{
				case 0:
					SetChild(new FBehCheckExit(Sosed));
					break;
				case 1:
					SetChild(new FBehEatApple(Sosed));
					break;
				case 2:
					SetChild(new FBehFunJerks(Sosed));
					break;
				case 3:
					SetChild(new FBehWashHand(Sosed));
					break;
				case 4:
					SetChild(new FBehEatTost(Sosed));
					break;
				case 5:
				{
					const FVector Room = HN::FindRoomLocation(TEXT("tvroom"));
					AFlatObject* Mop = HN::FindNearestFlatObjectWithTag(TEXT("round1_mop"), Sosed->GetActorLocation());
					AFlatObject* Bucket = HN::FindNearestFlatObjectWithTag(TEXT("round1_bucket"), Sosed->GetActorLocation());
					SetChild(new FBehCleanFloor(Sosed, Bucket, Mop, Room));
					break;
				}
				case 6:
				{
					const FVector Room = HN::FindRoomLocation(TEXT("hall"));
					AFlatObject* Mop = HN::FindNearestFlatObjectWithTag(TEXT("round1_mop"), Sosed->GetActorLocation());
					AFlatObject* Bucket = HN::FindNearestFlatObjectWithTag(TEXT("round1_bucket"), Sosed->GetActorLocation());
					SetChild(new FBehCleanFloor(Sosed, Bucket, Mop, Room));
					break;
				}
				case 7:
					SetChild(new FBehLookAround(Sosed, HN::FindRoomLocation(TEXT("lobby")), 5.f));
					break;
				}
			}
		}
	}
	else if ((uint32)(State - 2) < 3 || State == 5)
	{
		if (Child && Child->bFinished)
		{
			StartWatchTV();
		}
	}
	CheckRoundAttack(Sosed, Trapper, NoiseTimer, DeltaSeconds);
}

// 0x126750: attacks when he sees the player; a radio is switched off by hunting; a loud noise is checked, a dangerous one
// starts a hunt there
void FBehRound1::OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	if (!NoiseChild(Category, Location, Source))
	{
		return;
	}
	if (0.f < Sosed->GetHumanVisibility(Sosed->Human, true))
	{
		Sosed->StartAttack();
		return;
	}
	if (Source && Source->IsA(AFlatRadio::StaticClass()))
	{
		ASosed* const Neighbor = Sosed;
		Neighbor->StartHunt();
		Neighbor->Root->SetChild(new FBehInteractOff(Neighbor, static_cast<AFlatObject*>(Source)));
		static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
		return;
	}
	NoiseTimer = 1.f;
	if (Category == ESoundCategory::FSC_Loud)
	{
		FBehavior* Look = new FBehLookAround(Sosed, Location, 5.f);
		SetChild(nullptr);
		Child = Look;
		State = 5;
		return;
	}
	if (Category != ESoundCategory::FSC_Danger)
	{
		return;
	}
	ASosed* const Neighbor = Sosed;
	Neighbor->StartHunt();
	Neighbor->Root->SetChild(new FBehLookAround(Neighbor, Location, 5.f));
	static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
}

// 0x124830: the player using a key or the tool makes him hunt, checking the exit first
void FBehRound1::OnGameAction(const FString& Action)
{
	if (!GameActionChild(Action))
	{
		return;
	}
	if (Action == TEXT("backdoor"))
	{
		bBackdoor = true;
	}
	else if (Action == TEXT("take_tool"))
	{
		bTakeTool = true;
	}
	else if (Action == TEXT("take_ultraviolet"))
	{
		UltravioletTimer = 10.f;
		bTakeUltraviolet = true;
	}
	else if (Action == TEXT("apply_key") || Action == TEXT("apply_tool"))
	{
		ASosed* const Neighbor = Sosed;
		Neighbor->StartHunt();
		Neighbor->Root->SetChild(new FBehCheckExit(Neighbor));
		static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
	}
}

// ============================================================================================ FBehRound2

// 0x1067E0
FBehRound2::FBehRound2(ASosed* InSosed)
	: FBehRoundBase(InSosed, TEXT("Round2"))
	, State(0)
	, Trapper(nullptr)
	, NoiseTimer(0.f)
	, bBoxA(false)
	, bBoxG(true)
	, bTakeTool(false)
{
	Trapper = HN::FindTrapper();
	Sosed->SetActorLocation(FVector(-120.f, 1120.f, 180.f));
	bBoxA = false;
	bBoxG = true;
	SetChild(new FBehWait(Sosed, 1.f));
	State = 0;
	bTakeTool = false;
}

// 0x12EF20: one to one and a half minutes at the car
void FBehRound2::StartRepairCar()
{
	FBehavior* Repair = new FBehRepairCar(Sosed, HN::RandomFloat(30.f) + 60.f);
	SetChild(nullptr);
	State = 2;
	Child = Repair;
}

// 0x142390: repairs the car and in between moves the boxes around, checks the exit, eats or washes his hands (switching
// the ultraviolet lamp on there); after the key was taken he goes to the lobby and does one of these; after the
// ultraviolet lamp was taken he cleans the kitchen, looks at the picture, washes his hands and hunts
void FBehRound2::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished)
	{
		return;
	}
	switch (State)
	{
	case 0:
		if (Child && Child->bFinished)
		{
			HN::ApplyRoundTags(Sosed->Round);
			const FVector Room = HN::FindRoomLocation(TEXT("round2_box_a"));
			AFlatObject* Box = HN::FindNearestFlatObjectWithTag(TEXT("round2_box_v"), Sosed->GetActorLocation());
			FBehavior* Move = new FBehMoveObject(Sosed, Box, Room);
			SetChild(nullptr);
			Child = Move;
			State = 1;
		}
		break;
	case 1:
	case 3:
		if (Child && Child->bFinished)
		{
			StartRepairCar();
		}
		break;
	case 2:
	case 6:
		if (Child && Child->bFinished)
		{
			const bool bAfterKey = State == 6;
			const int32 Roll = bAfterKey ? FMath::Rand() % 3 : FMath::Rand() % 4;
			if (Roll == 0)
			{
				if (FMath::Rand() % 2 < 1)
				{
					const FVector Room = HN::FindRoomLocation(bBoxG ? TEXT("round2_box_g") : TEXT("round2_box_b"));
					AFlatObject* Box = HN::FindNearestFlatObjectWithTag(TEXT("round2_box_b"), Sosed->GetActorLocation());
					SetChild(new FBehMoveObject(Sosed, Box, Room));
					State = 3;
					bBoxG = !bBoxG;
				}
				else if (!bTakeTool || bBoxA)
				{
					const FVector Room = HN::FindRoomLocation(bBoxA ? TEXT("round2_box_a") : TEXT("round2_box_v"));
					AFlatObject* Box = HN::FindNearestFlatObjectWithTag(TEXT("round2_box_v"), Sosed->GetActorLocation());
					SetChild(new FBehMoveObject(Sosed, Box, Room));
					State = 3;
					bBoxA = !bBoxA;
				}
				else if (!bAfterKey)
				{
					ASosed* const Neighbor = Sosed;
					Neighbor->StartHunt();
					Neighbor->Root->SetChild(new FBehComplexMove(Neighbor, HN::FindRoomLocation(TEXT("round2_box_a"))));
					static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
					return;
				}
				else
				{
					// state 10 is overwritten right away in the original
					State = 10;
					SetChild(new FBehComplexMove(Sosed, HN::FindRoomLocation(TEXT("round2_box_a"))));
					State = 3;
				}
			}
			else if (Roll == 1)
			{
				SetChild(new FBehCheckExit(Sosed));
				State = 3;
			}
			else if (Roll == 2 && !bAfterKey)
			{
				if (FMath::Rand() % 100 < 30)
				{
					SetChild(new FBehEatTost(Sosed));
				}
				else
				{
					SetChild(new FBehEatApple(Sosed));
				}
				State = 3;
			}
			else
			{
				SetChild(new FBehComplexMove(Sosed, HN::FindNearestFlatObjectWithTag(TEXT("round2_washhand"), Sosed->GetActorLocation())));
				State = 4;
			}
		}
		break;
	case 4:
		if (Child && Child->bFinished)
		{
			AFlatObject* Lamp = Cast<AFlatUltraviolet>(HN::FindNearestFlatObjectWithTag(TEXT("round2_ultraviolet"), Sosed->GetActorLocation()));
			if (Lamp && HN::Dist2D(Lamp->GetActorLocation(), Sosed->GetActorLocation()) < 100.f)
			{
				SetInteractiveActive(Lamp, true);
			}
			SetChild(new FBehWashHand(Sosed, HN::FindNearestFlatObjectWithTag(TEXT("round2_washhand"), Sosed->GetActorLocation())));
			State = 5;
		}
		break;
	case 5:
		if (Child && Child->bFinished)
		{
			AFlatObject* Lamp = Cast<AFlatUltraviolet>(HN::FindNearestFlatObjectWithTag(TEXT("round2_ultraviolet"), Sosed->GetActorLocation()));
			if (Lamp && HN::Dist2D(Lamp->GetActorLocation(), Sosed->GetActorLocation()) < 100.f)
			{
				SetInteractiveActive(Lamp, false);
			}
			StartRepairCar();
		}
		break;
	case 7:
		if (Child && Child->bFinished)
		{
			SetChild(new FBehComplexMove(Sosed, HN::FindNearestFlatObjectWithTag(TEXT("round2_picture"), Sosed->GetActorLocation())));
			State = 8;
		}
		break;
	case 8:
		if (Child && Child->bFinished)
		{
			SetChild(new FBehComplexMove(Sosed, HN::FindNearestFlatObjectWithTag(TEXT("round2_washhand"), Sosed->GetActorLocation())));
			State = 9;
		}
		break;
	case 9:
	case 10:
		if (Child && Child->bFinished)
		{
			// the original goes on with its attack check after the hunt replaced it; the values are the ones it reads
			ASosed* const Neighbor = Sosed;
			ATrapper* const RoundTrapper = Trapper;
			float Timer = NoiseTimer;
			Neighbor->StartHunt();
			CheckRoundAttack(Neighbor, RoundTrapper, Timer, DeltaSeconds);
			return;
		}
		break;
	}
	CheckRoundAttack(Sosed, Trapper, NoiseTimer, DeltaSeconds);
}

// 0x126960: as FBehRound1::OnNoise
void FBehRound2::OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source)
{
	if (!NoiseChild(Category, Location, Source))
	{
		return;
	}
	if (0.f < Sosed->GetHumanVisibility(Sosed->Human, true))
	{
		Sosed->StartAttack();
		return;
	}
	if (Source && Source->IsA(AFlatRadio::StaticClass()))
	{
		ASosed* const Neighbor = Sosed;
		Neighbor->StartHunt();
		Neighbor->Root->SetChild(new FBehInteractOff(Neighbor, static_cast<AFlatObject*>(Source)));
		static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
		return;
	}
	NoiseTimer = 1.f;
	if (Category == ESoundCategory::FSC_Loud)
	{
		FBehavior* Look = new FBehLookAround(Sosed, Location, 5.f);
		SetChild(nullptr);
		Child = Look;
		State = 3;
		return;
	}
	if (Category != ESoundCategory::FSC_Danger)
	{
		return;
	}
	ASosed* const Neighbor = Sosed;
	Neighbor->StartHunt();
	Neighbor->Root->SetChild(new FBehLookAround(Neighbor, Location, 5.f));
	static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
}

// 0x124A90
void FBehRound2::OnGameAction(const FString& Action)
{
	if (!GameActionChild(Action))
	{
		return;
	}
	if (Action == TEXT("take_key"))
	{
		FBehavior* Move = new FBehComplexMove(Sosed, HN::FindRoomLocation(TEXT("lobby")), 60.f);
		SetChild(nullptr);
		Child = Move;
		State = 6;
	}
	else if (Action == TEXT("take_tool"))
	{
		bTakeTool = true;
	}
	else if (Action == TEXT("take_ultraviolet"))
	{
		const FVector Kitchen = HN::FindRoomLocation(TEXT("kitchen"));
		AFlatObject* Mop = HN::FindNearestFlatObjectWithTag(TEXT("round2_mop"), Sosed->GetActorLocation());
		AFlatObject* Bucket = HN::FindNearestFlatObjectWithTag(TEXT("round2_bucket"), Sosed->GetActorLocation());
		FBehavior* Clean = new FBehCleanFloor(Sosed, Bucket, Mop, Kitchen);
		SetChild(nullptr);
		Child = Clean;
		State = 7;
	}
	else if (Action == TEXT("apply_key") || Action == TEXT("apply_tool"))
	{
		ASosed* const Neighbor = Sosed;
		Neighbor->StartHunt();
		Neighbor->Root->SetChild(new FBehCheckExit(Neighbor));
		static_cast<FBehHunt*>(Neighbor->Root)->State = 2;
	}
}

// ============================================================================================ FBehSearchPatrul

// 0x106960: two to four groups of spots (doors, hiding places, crossings; no windows)
FBehSearchPatrul::FBehSearchPatrul(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("SearchPatrul"))
	, State(0)
	, Count(1)
	, MaxCount(0)
{
	Count = 1;
	MaxCount = FMath::Rand() % 3 + 2;
	ATrapper* Trapper = HN::FindTrapper();
	if (Trapper)
	{
		Remaining.SetNum(Trapper->Entries.Num());
		for (int32 i = 0; i < Trapper->Entries.Num(); i++)
		{
			Remaining[i] = &Trapper->Entries[i];
		}
	}
	for (int32 i = 0; i < Remaining.Num(); i++)
	{
		if (Remaining[i]->Window)
		{
			Remaining.RemoveAt(i);
			i--;
		}
	}
	BuildGroup();
	NextSearchPoint();
}

// 0x122780
void FBehSearchPatrul::BuildGroup()
{
	int32 Best = -1;
	float BestProbability = 0.f;
	for (int32 i = 0; i < Remaining.Num(); i++)
	{
		if (Best < 0 || Remaining[i]->Probability < BestProbability)
		{
			BestProbability = Remaining[i]->Probability;
			Best = i;
		}
	}
	Group.Empty();
	if (Best < 0)
	{
		return;
	}
	Group.Add(Remaining[Best]);
	Remaining.RemoveAt(Best);
	for (int32 i = 0; i < Remaining.Num(); i++)
	{
		if (HN::Dist2D(Group[0]->Location, Remaining[i]->Location) < 500.f)
		{
			Group.Add(Remaining[i]);
			Remaining.RemoveAt(i);
			i--;
		}
	}
}

// 0x146AD0
void FBehSearchPatrul::NextSearchPoint()
{
	SetChild(nullptr);
	if (Group.Num() < 1)
	{
		bFinished = true;
		return;
	}
	State = StartSearchPoint(this, Sosed, Group[0]);
	Group.RemoveAt(0);
}

// 0x143DA0: looks around a second at each spot it walked to
void FBehSearchPatrul::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			SetChild(nullptr);
			SetChild(new FBehLookAround(Sosed, 1.f));
			State = 1;
		}
	}
	else if (State == 1 && Child->bFinished)
	{
		if (Group.Num() < 1)
		{
			if (MaxCount <= Count)
			{
				bFinished = true;
				return;
			}
			Count++;
			BuildGroup();
		}
		NextSearchPoint();
	}
}

// ============================================================================================ FBehSearchPerambulation

// 0x106BB0
FBehSearchPerambulation::FBehSearchPerambulation(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("SearchPerambulation"))
	, State(0)
{
	BuildList();
	NextSearchPoint();
}

// 0x122B50: all spots but windows, from the most likely one on to the nearest remaining one each time
void FBehSearchPerambulation::BuildList()
{
	TArray<FTrapperEntry*> List;
	ATrapper* Trapper = HN::FindTrapper();
	if (Trapper)
	{
		for (int32 i = 0; i < Trapper->Entries.Num(); i++)
		{
			List.Add(&Trapper->Entries[i]);
		}
	}
	for (int32 i = 0; i < List.Num(); i++)
	{
		if (List[i]->Window)
		{
			List.RemoveAt(i);
			i--;
		}
	}
	Points.Empty();
	while (0 < List.Num())
	{
		int32 Pick = -1;
		float Best = 0.f;
		if (Points.Num() < 1)
		{
			for (int32 i = 0; i < List.Num(); i++)
			{
				if (Pick < 0 || Best < List[i]->Probability)
				{
					Best = List[i]->Probability;
					Pick = i;
				}
			}
		}
		else
		{
			const FTrapperEntry* Last = Points[Points.Num() - 1];
			for (int32 i = 0; i < List.Num(); i++)
			{
				const float Distance = HN::Dist2D(Last->Location, List[i]->Location);
				if (Pick < 0 || Distance < Best)
				{
					Best = Distance;
					Pick = i;
				}
			}
		}
		Points.Add(List[Pick]);
		List.RemoveAt(Pick);
	}
}

// 0x146C50
void FBehSearchPerambulation::NextSearchPoint()
{
	SetChild(nullptr);
	if (Points.Num() < 1)
	{
		bFinished = true;
		return;
	}
	State = StartSearchPoint(this, Sosed, Points[0]);
	Points.RemoveAt(0);
}

// 0x143E90
void FBehSearchPerambulation::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child)
	{
		return;
	}
	if (State == 0)
	{
		if (Child->bFinished)
		{
			SetChild(nullptr);
			SetChild(new FBehLookAround(Sosed, 1.f));
			State = 1;
		}
	}
	else if (State == 1 && Child->bFinished)
	{
		if (Points.Num() < 1)
		{
			bFinished = true;
			return;
		}
		NextSearchPoint();
	}
}

// ============================================================================================ FBehSleep

// 0x107030: the bed nearest to him
FBehSleep::FBehSleep(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("Sleep"))
	, State(0)
	, Bed(nullptr)
{
	Bed = HN::FindNearestFlatObjectWithTag(TEXT("bed"), Sosed->GetActorLocation());
	if (!Bed)
	{
		bFinished = true;
		return;
	}
	SetChild(new FBehComplexMove(Sosed, Bed));
	State = 0;
}

// 0x10A9A0 (FUN_140109440)
FBehSleep::~FBehSleep()
{
	if (!Sosed->bTearingDown)
	{
		Sosed->ResetAnimation();
	}
	Sosed->bWatchObjects = true;
}

// 0x144670
void FBehSleep::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationBedStart, 1, false));
		State = 1;
	}
	else if (State == 1)
	{
		Sosed->bWatchObjects = false;
		SetChild(new FBehWait(Sosed, 10.f));
		State = 2;
	}
	else if (State == 2)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationBedEnd, 1, false));
		State = 3;
	}
	else if (State == 3)
	{
		Bed->SetMode(EFlatObjectMode::FOM_Free);
		Sosed->ResetAnimation();
		bFinished = true;
	}
}

// ============================================================================================ FBehWashBody

// 0x107440: the bath nearest to him
FBehWashBody::FBehWashBody(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("WashBody"))
	, State(0)
	, Bath(nullptr)
{
	Bath = HN::FindNearestFlatObjectWithTag(TEXT("bath"), Sosed->GetActorLocation());
	if (Bath)
	{
		SetChild(new FBehComplexMove(Sosed, Bath));
		State = 0;
		return;
	}
	bFinished = true;
}

// 0x144890: water on, in, wash, out, water off
void FBehWashBody::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	switch (State)
	{
	case 0:
		SetChild(new FBehAnim(Sosed, Sosed->animationBathOpen, 1, false));
		State = 1;
		return;
	case 1:
		SetChild(new FBehAnim(Sosed, Sosed->animationBathIn, 1, false));
		State = 2;
		return;
	case 2:
		SetChild(new FBehAnim(Sosed, Sosed->animationBathWash, 1, false));
		State = 3;
		return;
	case 3:
		SetChild(new FBehAnim(Sosed, Sosed->animationBathOut, 1, false));
		State = 4;
		return;
	case 4:
		SetChild(new FBehAnim(Sosed, Sosed->animationBathOpen, 1, true));
		State = 5;
		return;
	case 5:
		bFinished = true;
		return;
	}
}

// ============================================================================================ FBehWashHand

// 0x107660: the washbasin nearest to him
FBehWashHand::FBehWashHand(ASosed* InSosed)
	: FBehavior(InSosed, TEXT("WashHand"))
	, State(0)
	, Washbasin(nullptr)
{
	Init(HN::FindNearestFlatObjectWithTag(TEXT("washbasin"), Sosed->GetActorLocation()));
}

// 0x107840
FBehWashHand::FBehWashHand(ASosed* InSosed, AFlatObject* InWashbasin)
	: FBehavior(InSosed, TEXT("WashHand"))
	, State(0)
	, Washbasin(nullptr)
{
	Init(InWashbasin);
}

// 0x116470
void FBehWashHand::Init(AFlatObject* InWashbasin)
{
	Washbasin = InWashbasin;
	if (InWashbasin)
	{
		SetChild(new FBehComplexMove(Sosed, Washbasin));
		State = 0;
		return;
	}
	bFinished = true;
}

// 0x144AE0
void FBehWashHand::Update(float DeltaSeconds)
{
	if (!UpdateChild(DeltaSeconds))
	{
		return;
	}
	if (bFinished || !Child || !Child->bFinished)
	{
		return;
	}
	if (State == 0)
	{
		SetChild(new FBehAnim(Sosed, Sosed->animationWashHands, 1, true));
		State = 1;
	}
	else if (State == 1)
	{
		bFinished = true;
	}
}
