// Level helpers - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe)

#include "HelloNeighbour.h"
#include "GameActors.h"
#include "FlatObject.h"
#include "Characters.h"
#include "Sosed.h"
#include "GameModes.h"

// ============================================================================================ AAmbienceVolume

// 0xFB2C0
AAmbienceVolume::AAmbienceVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	OnActorBeginOverlap.AddDynamic(this, &AAmbienceVolume::SignOnBeginOverlap);
	OnActorEndOverlap.AddDynamic(this, &AAmbienceVolume::SignOnEndOverlap);
}

// 0x131FC0
void AAmbienceVolume::SignOnBeginOverlap(AActor* OtherActor)
{
	if (OtherActor->GetClass()->IsChildOf(AHuman::StaticClass()))
	{
		HN::FindMusic()->OnEnterVolume(this);
	}
}

// 0x132020
void AAmbienceVolume::SignOnEndOverlap(AActor* OtherActor)
{
	if (OtherActor->GetClass()->IsChildOf(AHuman::StaticClass()))
	{
		HN::FindMusic()->OnLeaveVolume(this);
	}
}

// ============================================================================================ AEventMgr

// 0xFB690
AEventMgr::AEventMgr(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
}

// 0x10C650
void AEventMgr::BeginDestroy()
{
	Super::BeginDestroy();
	for (int32 i = 0; i < Events.Num(); i++)
	{
		FMemory::Free(Events[i]);
	}
	Events.Empty();
}

// 0x133140
void AEventMgr::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

void AEventMgr::AddEvent(int32 EventType, const FVector& Location)
{
	FHNEvent* Event = (FHNEvent*)FMemory::Malloc(sizeof(FHNEvent));
	Events.Add(Event);
	Events.Last()->EventType = EventType;
	Events.Last()->Time = GetWorld()->GetTimeSeconds();
	Events.Last()->Location = Location;
}

// FUN_14014A880
void AEventMgr::AddTakeEvent(const FVector& Location)
{
	AddEvent(FHNEvent::Take, Location);
}

// FUN_14014A770
void AEventMgr::AddDropEvent(const FVector& Location)
{
	AddEvent(FHNEvent::Drop, Location);
}

// FUN_14014A660
void AEventMgr::AddCaughtEvent(const FVector& Location)
{
	AddEvent(FHNEvent::Caught, Location);
}

// FUN_14014A990
void AEventMgr::AddMantrapEvent(const FVector& Location)
{
	AddEvent(FHNEvent::Mantrap, Location);
}

// ============================================================================================ billboard actors

// The original loads the editor sprites with ConstructorHelpers::FObjectFinder in each constructor
static UTexture2D* FindSprite(const TCHAR* Path)
{
	ConstructorHelpers::FObjectFinder<UTexture2D> Finder(Path);
	return Finder.Object;
}

// 0xFB6D0
AFakeFurniture::AFakeFurniture(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	billboardComponent = ObjectInitializer.CreateDefaultSubobject<UBillboardComponent>(this, TEXT("BillboardComponent"));
	RootComponent = billboardComponent;
	billboardComponent->Sprite = FindSprite(TEXT("Texture2D'/Game/rand_place.rand_place'"));
}

// 0x133140
void AFakeFurniture::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

// 0xFD8F0
AImportantPoint::AImportantPoint(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	billboardComponent = ObjectInitializer.CreateDefaultSubobject<UBillboardComponent>(this, TEXT("BillboardComponent"));
	RootComponent = billboardComponent;
	billboardComponent->Sprite = FindSprite(TEXT("Texture2D'/Game/important_point.important_point'"));
}

// 0x133140
void AImportantPoint::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

// 0xFDA30
AMarker::AMarker(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	billboardComponent = ObjectInitializer.CreateDefaultSubobject<UBillboardComponent>(this, TEXT("BillboardComponent"));
	RootComponent = billboardComponent;
	billboardComponent->Sprite = FindSprite(TEXT("Texture2D'/Game/rand_place.rand_place'"));
}

// 0x133140
void AMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
}

// 0xFE5C0
ARandPlace::ARandPlace(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	billboardComponent = ObjectInitializer.CreateDefaultSubobject<UBillboardComponent>(this, TEXT("BillboardComponent"));
	RootComponent = billboardComponent;
	billboardComponent->Sprite = FindSprite(TEXT("Texture2D'/Game/rand_place.rand_place'"));
	targetCalss = nullptr;
}

ASosedActionsVolume::ASosedActionsVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}

// ============================================================================================ AGestMgr

// 0xFD3C0
AGestMgr::AGestMgr(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	for (int32 i = 0; i < 2; i++)
	{
		Buttons[i].bDown = false;
		Buttons[i].StartPosition = FVector2D::ZeroVector;
		Buttons[i].Events[0] = Buttons[i].Events[1] = Buttons[i].Events[2] = Buttons[i].Events[3] = nullptr;
	}
}

// FUN_140117750
void AGestMgr::ClearEvents()
{
	for (int32 i = 0; i < 2; i++)
	{
		for (int32 j = 0; j < 4; j++)
		{
			if (Buttons[i].Events[j])
			{
				FMemory::Free(Buttons[i].Events[j]);
				Buttons[i].Events[j] = nullptr;
			}
		}
	}
}

static FGestEvent* NewGestEvent(uint8 Type, const FVector2D& Position)
{
	FGestEvent* Event = (FGestEvent*)FMemory::Malloc(sizeof(FGestEvent));
	if (Event)
	{
		Event->Type = Type;
		Event->Position = Position;
		Event->Delta = FVector2D::ZeroVector;
	}
	return Event;
}

// FUN_140135E20: the events of this frame for the left and the right mouse button
void AGestMgr::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ClearEvents();
	const FKey Keys[2] = { FKey(TEXT("LeftMouseButton")), FKey(TEXT("RightMouseButton")) };
	APlayerController* Controller = GetWorld()->GetFirstPlayerController();
	FVector2D MousePosition;
	if (!GetWorld()->GetGameViewport()->GetMousePosition(MousePosition))
	{
		return;
	}
	for (int32 i = 0; i < 2; i++)
	{
		FGestButton& Button = Buttons[i];
		if (!Controller->IsInputKeyDown(Keys[i]))
		{
			if (Button.bDown)
			{
				Button.bDown = false;
				Button.Events[1] = NewGestEvent(1, MousePosition);
				Button.Events[2] = NewGestEvent(2, MousePosition);
				if (FVector2D::Distance(Button.StartPosition, MousePosition) < 5.f)
				{
					Button.Events[3] = NewGestEvent(3, MousePosition);
				}
			}
		}
		else
		{
			if (!Button.bDown)
			{
				Button.bDown = true;
				Button.StartPosition = MousePosition;
				Button.Events[0] = NewGestEvent(0, MousePosition);
			}
			Button.Events[2] = NewGestEvent(2, MousePosition);
		}
	}
}

// ============================================================================================ AMusic

// 0xFE3C0
AMusic::AMusic(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	AudioComponent = ObjectInitializer.CreateDefaultSubobject<UAudioComponent>(this, TEXT("AudioComponent"));
	RootComponent = AudioComponent;
	AudioComponent->OnAudioFinished.AddDynamic(this, &AMusic::SignOnAudioFinished);
}

// 0x10DA90
void AMusic::BeginPlay()
{
	Super::BeginPlay();
	Place = 1;
	Playing = 0;
	Fade = 2;
	AudioComponent->SetVolumeMultiplier(0.f);
	Sosed = ASosed::FindSosed();
	Pending = nullptr;
	Human = HN::FindHuman();
	LastLighting = -1;
}

// SignOnAudioFinished (exec thunk): the caught jingle ended
void AMusic::SignOnAudioFinished()
{
	if (Playing == 10)
	{
		Playing = 0;
		if (!AudioComponent->Sound)
		{
			Fade = 2;
		}
		else
		{
			Pending = nullptr;
			Fade = 1;
		}
	}
}

// FUN_140149D90
void AMusic::FadeTo(USoundCue* Sound, bool bInstant)
{
	if (!bInstant)
	{
		if (AudioComponent->Sound)
		{
			Pending = Sound;
			Fade = 1;
			return;
		}
		if (!Sound)
		{
			Fade = 2;
			return;
		}
		Pending = nullptr;
		AudioComponent->SetVolumeMultiplier(0.f);
		AudioComponent->SetSound(Sound);
		AudioComponent->Play(0.f);
		Fade = 0;
		return;
	}
	Pending = nullptr;
	AudioComponent->SetVolumeMultiplier(1.f);
	AudioComponent->SetSound(Sound);
	Fade = 2;
	if (Sound)
	{
		AudioComponent->Play(0.f);
	}
}

// FUN_140123470
void AMusic::OnEnterVolume(AActor* Volume)
{
	if (Volume->ActorHasTag(TEXT("human_house")))
	{
		Place = 1;
		return;
	}
	if (Volume->ActorHasTag(TEXT("sosed_house")))
	{
		Place = 2;
	}
}

// FUN_140123500
void AMusic::OnLeaveVolume(AActor* Volume)
{
	if (Volume->ActorHasTag(TEXT("human_house")) || Volume->ActorHasTag(TEXT("sosed_house")))
	{
		Place = 0;
	}
}

// FUN_140123760
void AMusic::OnCaught()
{
	USoundCue* Sound = Catch;
	Pending = nullptr;
	AudioComponent->SetVolumeMultiplier(1.f);
	AudioComponent->SetSound(Sound);
	Fade = 2;
	if (Sound)
	{
		AudioComponent->Play(0.f);
	}
	Playing = 10;
}

// FUN_140131210
void AMusic::PlayDream(USoundCue* Sound)
{
	Pending = nullptr;
	if (Sound)
	{
		Playing = 11;
		AudioComponent->SetVolumeMultiplier(1.f);
		AudioComponent->SetSound(Sound);
		Fade = 2;
		AudioComponent->Play(0.f);
		return;
	}
	Playing = 0;
	AudioComponent->SetVolumeMultiplier(1.f);
	AudioComponent->SetSound(nullptr);
	Fade = 2;
}

// FUN_140112420
static bool HumanCanSee(AHuman* Human, AActor* Actor)
{
	return Human->CanSeeLocation(Actor->GetActorLocation());
}

// 0x138840
void AMusic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Sosed)
	{
		Sosed = ASosed::FindSosed();
	}
	if (!Human)
	{
		Human = HN::FindHuman();
	}
	if (!Mode)
	{
		Mode = Cast<AModeGameplay>(GetWorld()->GetAuthGameMode());
	}
	if (Fade == 1)
	{
		const float Volume = AudioComponent->VolumeMultiplier - DeltaSeconds;
		if (0.f < Volume)
		{
			AudioComponent->SetVolumeMultiplier(Volume);
		}
		else
		{
			AudioComponent->SetVolumeMultiplier(1.f);
			if (!Pending)
			{
				AudioComponent->Stop();
				AudioComponent->SetSound(nullptr);
				Fade = 2;
			}
			else
			{
				AudioComponent->SetSound(Pending);
				AudioComponent->Play(0.f);
				Pending = nullptr;
				Fade = 0;
			}
		}
	}
	else if (Fade == 0)
	{
		const float Volume = DeltaSeconds + AudioComponent->VolumeMultiplier;
		if (Volume < 1.f)
		{
			AudioComponent->SetVolumeMultiplier(Volume);
		}
		else
		{
			AudioComponent->SetVolumeMultiplier(1.f);
			Fade = 2;
		}
	}
	if ((uint32)(Playing - 10) < 2)
	{
		return;
	}
	// the sound playing now, or the one coming after the fade out
	USoundCue* Current = (Fade & ~2) == 0 ? (USoundCue*)AudioComponent->Sound : Pending;
	USoundCue* Target = nullptr;
	bool bByPlace = !Sosed || !Human;
	if (!bByPlace)
	{
		HumanCanSee(Human, Sosed);
		const ESosedMode::Type SosedMode = (ESosedMode::Type)Sosed->Mode.GetValue();
		if (SosedMode == ESosedMode::ESM_Attack)
		{
			Playing = 1;
			if (Current == Attack)
			{
				return;
			}
			FadeTo(Attack, true);
			return;
		}
		bool bIdleCheck = true;
		if (SosedMode == ESosedMode::ESM_Hunt)
		{
			if (HN::Dist2D(Human->GetActorLocation(), Sosed->GetActorLocation()) <= 1000.f || HumanCanSee(Human, Sosed))
			{
				Playing = 3;
				Target = Hunt;
				bIdleCheck = false;
			}
		}
		if (bIdleCheck)
		{
			bByPlace = true;
			if ((uint8)Sosed->Mode < 2
				&& (HN::Dist2D(Human->GetActorLocation(), Sosed->GetActorLocation()) <= 1000.f || HumanCanSee(Human, Sosed)))
			{
				Playing = 2;
				Target = Idle;
				bByPlace = false;
			}
		}
	}
	if (bByPlace)
	{
		if (Place == 1)
		{
			// the player's house is silent
			Playing = 0;
			if (!Current)
			{
				return;
			}
			FadeTo(nullptr, false);
			return;
		}
		if (Place == 2)
		{
			Playing = 4;
			Target = House;
		}
		else if (Place == 0)
		{
			const int32 Lighting = Mode->LightingIndex;
			if (LastLighting == Lighting && (uint32)(Playing - 5) < 4)
			{
				return;
			}
			LastLighting = Lighting;
			if (Lighting == 0)
			{
				Playing = 5;
				Target = Night;
			}
			else if (Lighting == 1)
			{
				Playing = 6;
				Target = Morning;
			}
			else if (Lighting == 2)
			{
				Playing = 7;
				Target = Day;
			}
			else
			{
				Playing = 8;
				Target = Evening;
			}
		}
		else
		{
			return;
		}
	}
	if (Current == Target)
	{
		return;
	}
	FadeTo(Target, false);
}

// ============================================================================================ ATrapper

// FUN_1400FFE60
ATrapper::ATrapper(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	tomatoClass = mantrapClass = cameraClass = doorBucketClass = chairClass = nullptr;
	// (the original grows the path to 10000 entries and empties it again)
	HumanPath.SetNum(10000);
	HumanPath.SetNum(0);
	PathTimer = 0.f;
	bDebug = false;
	Human = nullptr;
	HouseArea = nullptr;
	MaxWeight = 0.f;
}

// FUN_14010DB60
void ATrapper::BeginPlay()
{
	Super::BeginPlay();
	HouseArea = nullptr;
	for (TObjectIterator<ANavMeshBoundsVolume> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(TEXT("sosed_actions")))
		{
			HouseArea = *It;
			break;
		}
	}
	Human = HN::FindHuman();
	UpdateEntries();
	// one of each object class with random places is spawned at one of them
	TArray<UClass*> Classes;
	for (TObjectIterator<ARandPlace> It; It; ++It)
	{
		if (It->IsActorInitialized())
		{
			Classes.AddUnique(It->targetCalss);
		}
	}
	for (int32 i = 0; i < Classes.Num(); i++)
	{
		AFlatObject* Object = Cast<AFlatObject>(GetWorld()->SpawnActor(Classes[i], nullptr, nullptr, FActorSpawnParameters()));
		PlaceAtRandPlace(Object);
	}
}

// 0x1119B0
bool ATrapper::IsInsideHouseArea(const FVector& Location)
{
	FVector Origin;
	FVector Extent;
	HouseArea->GetActorBounds(false, Origin, Extent);
	return Origin.X - Extent.X <= Location.X && Location.X < Extent.X + Origin.X
		&& Origin.Y - Extent.Y <= Location.Y && Location.Y < Extent.Y + Origin.Y
		&& Origin.Z - Extent.Z <= Location.Z && Location.Z < Extent.Z + Origin.Z;
}

// FUN_14012E610
bool ATrapper::PlaceAtRandPlace(AFlatObject* Object)
{
	TArray<ARandPlace*> Places;
	for (TObjectIterator<ARandPlace> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->targetCalss == Object->GetClass())
		{
			Places.Add(*It);
		}
	}
	if (Places.Num() < 1)
	{
		return false;
	}
	const int32 Index = FMath::Rand() % Places.Num();
	Object->SetActorLocation(Places[Index]->GetActorLocation());
	Object->SetActorRotation(Places[Index]->GetActorRotation());
	Object->StorePlacement(0);
	return true;
}

// FUN_14013A3A0: records the player's path (every 50 units) and his visits of the spots
void ATrapper::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Human)
	{
		PathTimer = DeltaSeconds + PathTimer;
		if (0.15f <= PathTimer)
		{
			// (fmod by 0.3 keeps the timer above 0.15 for a while, so the path is checked every frame then)
			PathTimer = FMath::Fmod(PathTimer, 0.3f);
			const FVector Location = Human->GetActorLocation();
			if (HumanPath.Num() < 1 || 50.f <= HN::Dist2D(HumanPath.Last(), Location))
			{
				const float HalfHeight = Human->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
				const FVector Feet = Human->GetActorLocation();
				HumanPath.Add(FVector(Feet.X, Feet.Y, Feet.Z - HalfHeight));
			}
			for (int32 i = 0; i < Entries.Num(); i++)
			{
				FTrapperEntry& Entry = Entries[i];
				if (50.f <= HN::Dist2D(Human->GetActorLocation(), Entry.Location) || Entry.Bed || Entry.Cupboard)
				{
					Entry.bInside = false;
				}
				else
				{
					Entry.TimeSinceVisit = 0.f;
					if (!Entry.bInside)
					{
						Entry.bInside = true;
						Entry.VisitCount++;
					}
				}
			}
		}
	}
	if (bDebug)
	{
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			const FTrapperEntry& Entry = Entries[i];
			FColor Color = FColor::Red;
			if (!Entry.Door && !Entry.Window)
			{
				Color = FColor::Yellow;
				if (!Entry.Point && !Entry.Barricade)
				{
					Color = FColor::Cyan;
					if (!Entry.Bed && !Entry.Cupboard)
					{
						Color = FColor::Green;
					}
				}
			}
			const FVector Point(Entry.Location.X, Entry.Location.Y, Entry.Location.Z + 15.f);
			DrawDebugPoint(GetWorld(), Point, 10.f, Color, false, -1.f, 0);
			FString Text;
			if (!Entry.Door && !Entry.Window && !Entry.Point && !Entry.Barricade && !Entry.Bed && !Entry.Cupboard)
			{
				Text = FString::FromInt((int32)(Entry.Probability * 100.f)) + TEXT("%");
			}
			else
			{
				Text = FString::FromInt(Entry.VisitCount) + TEXT(" - ") + FString::FromInt((int32)(Entry.Probability * 100.f)) + TEXT("%");
			}
			DrawDebugString(GetWorld(), Point, Text, nullptr, FColor::White, 0.1f);
		}
	}
}

// FUN_1401204C0
bool ATrapper::SegmentsIntersect(const FVector& P1, const FVector& P2, const FVector& Q1, const FVector& Q2, FVector& Out)
{
	const float DX = P2.X - P1.X;
	const float DY = P2.Y - P1.Y;
	const float OffY = P1.Y - Q1.Y;
	const float InvDenominator = 1.f / ((Q2.Y - Q1.Y) * DX - (Q2.X - Q1.X) * DY);
	const float A = (OffY * (Q2.X - Q1.X) - (P1.X - Q1.X) * (Q2.Y - Q1.Y)) * InvDenominator;
	const float B = (OffY * DX - (P1.X - Q1.X) * DY) * InvDenominator;
	if (0.f <= B && B <= 1.f && 0.f <= A && A <= 1.f)
	{
		Out.X = A * DX + P1.X;
		Out.Y = A * DY + P1.Y;
		float LowQ = Q1.Z;
		if (Q2.Z <= Q1.Z)
		{
			LowQ = Q2.Z;
		}
		float LowP = P1.Z;
		if (P2.Z <= P1.Z)
		{
			LowP = P2.Z;
		}
		if (LowQ <= LowP)
		{
			LowP = LowQ;
		}
		Out.Z = LowP;
		return true;
	}
	return false;
}

// FUN_14010F160: groups points within 200 units of a group's first point and averages each group
void ATrapper::ClusterCrossings(const TArray<FPathCrossing>& Points, TArray<FCrossingCluster>& Clusters)
{
	Clusters.SetNum(0, true);
	for (int32 i = 0; i < Points.Num(); i++)
	{
		int32 Found = -1;
		for (int32 k = 0; k < Clusters.Num(); k++)
		{
			if (FVector::Dist(Clusters[k].Members[0], Points[i].Location) < 200.f)
			{
				Found = k;
				break;
			}
		}
		if (Found < 0)
		{
			FCrossingCluster& Cluster = Clusters[Clusters.AddDefaulted()];
			Cluster.Center = FVector::ZeroVector;
			Cluster.Members.Add(Points[i].Location);
			Cluster.Count = Points[i].Count;
		}
		else
		{
			Clusters[Found].Members.Add(Points[i].Location);
			Clusters[Found].Count += Points[i].Count;
		}
	}
	for (int32 k = 0; k < Clusters.Num(); k++)
	{
		FCrossingCluster& Cluster = Clusters[k];
		Cluster.Center = FVector::ZeroVector;
		for (int32 m = 0; m < Cluster.Members.Num(); m++)
		{
			Cluster.Center.X = Cluster.Members[m].X + Cluster.Center.X;
			Cluster.Center.Y = Cluster.Members[m].Y + Cluster.Center.Y;
			Cluster.Center.Z = Cluster.Members[m].Z + Cluster.Center.Z;
		}
		const float Scale = 1.f / (float)Cluster.Members.Num();
		Cluster.Center = FVector(Scale * Cluster.Center.X, Scale * Cluster.Center.Y, Scale * Cluster.Center.Z);
	}
}

// FUN_14010ECF0: where the recorded path crosses itself, merged until the groups are stable
void ATrapper::FindCrossings(TArray<FPathCrossing>& OutCrossings)
{
	TArray<FPathCrossing> Points;
	for (int32 i = 2; i - 1 < HumanPath.Num() - 1; i++)
	{
		if (i < HumanPath.Num() - 1)
		{
			for (int32 j = i; j < HumanPath.Num() - 1; j++)
			{
				FVector Crossing;
				if (SegmentsIntersect(HumanPath[i - 2], HumanPath[i - 1], HumanPath[j], HumanPath[j + 1], Crossing))
				{
					FPathCrossing Point;
					Point.Location = Crossing;
					Point.Count = 1;
					Points.Add(Point);
				}
			}
		}
	}
	Crossings = Points;
	TArray<FCrossingCluster> Clusters;
	ClusterCrossings(Points, Clusters);
	do
	{
		Points.SetNum(0, true);
		for (int32 k = 0; k < Clusters.Num(); k++)
		{
			FPathCrossing Point;
			Point.Location = Clusters[k].Center;
			Point.Count = Clusters[k].Count;
			Points.Add(Point);
		}
		ClusterCrossings(Points, Clusters);
	}
	while (Points.Num() != Clusters.Num());
	OutCrossings.SetNum(Clusters.Num());
	for (int32 k = 0; k < Clusters.Num(); k++)
	{
		OutCrossings[k].Location = Clusters[k].Center;
		OutCrossings[k].Count = Clusters[k].Count;
	}
}

static bool IsPlainEntry(const FTrapperEntry& Entry)
{
	return !Entry.Door && !Entry.Window && !Entry.Point && !Entry.Barricade && !Entry.Bed && !Entry.Cupboard;
}

// Location of a spot's object: its bounds center (or the point's location)
static bool GetEntryObjectLocation(const FTrapperEntry& Entry, FVector& OutLocation)
{
	AFlatObject* Object = nullptr;
	if (Entry.Barricade)
	{
		OutLocation = Entry.Barricade->GetActorLocation();
		return true;
	}
	if (Entry.Bed)
	{
		Object = (AFlatObject*)Entry.Bed;
	}
	else if (Entry.Cupboard)
	{
		Object = (AFlatObject*)Entry.Cupboard;
	}
	else if (Entry.Door)
	{
		Object = (AFlatObject*)Entry.Door;
	}
	else if (Entry.Point)
	{
		OutLocation = Entry.Point->GetActorLocation();
		return true;
	}
	else if (Entry.Window)
	{
		Object = (AFlatObject*)Entry.Window;
	}
	if (!Object)
	{
		return false;
	}
	const FBox Box = Object->GetLocalBounds();
	const FVector Location = Object->GetActorLocation();
	OutLocation = FVector(Location.X + (Box.Min.X + Box.Max.X) * 0.5f, Location.Y + (Box.Max.Y + Box.Min.Y) * 0.5f,
		Location.Z + (Box.Max.Z + Box.Min.Z) * 0.5f);
	return true;
}

static FTrapperEntry MakeEntry(const FVector& Location)
{
	FTrapperEntry Entry;
	Entry.Location = Location;
	Entry.TimeSinceVisit = 3600.f;
	return Entry;
}

// FUN_140147BA0: the spots, and the weight of each (path crossings: how often; objects: visits), relative to the highest
void ATrapper::UpdateEntries()
{
	TArray<FPathCrossing> PathCrossings;
	FindCrossings(PathCrossings);
	// plain spots that are no longer crossings go
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		if (!IsPlainEntry(Entries[i]))
		{
			continue;
		}
		bool bCrossing = false;
		for (int32 k = 0; k < PathCrossings.Num(); k++)
		{
			if (Entries[i].Location.X == PathCrossings[k].Location.X && PathCrossings[k].Location.Y == Entries[i].Location.Y
				&& PathCrossings[k].Location.Z == Entries[i].Location.Z)
			{
				bCrossing = true;
				break;
			}
		}
		if (!bCrossing)
		{
			Entries.RemoveAt(i);
			i--;
		}
	}
	// new crossings inside the house that are not near another spot or a small object
	for (int32 k = 0; k < PathCrossings.Num(); k++)
	{
		const FVector Crossing = PathCrossings[k].Location;
		if (!IsInsideHouseArea(Crossing))
		{
			continue;
		}
		bool bFree = true;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			FVector Location;
			if (GetEntryObjectLocation(Entries[i], Location) && HN::Dist2D(Location, Crossing) < 100.f)
			{
				bFree = false;
				break;
			}
		}
		if (!bFree)
		{
			continue;
		}
		for (TObjectIterator<AFlatObject> It; It; ++It)
		{
			if (!It->IsActorInitialized() || It->FlatComponent->objectType > EFlatObjectType::FOT_Medium)
			{
				continue;
			}
			if (HN::Dist2D(It->GetActorLocation(), Crossing) < 50.f)
			{
				bFree = false;
				break;
			}
		}
		if (!bFree)
		{
			continue;
		}
		bool bExists = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Crossing.X == Entries[i].Location.X && Crossing.Y == Entries[i].Location.Y && Crossing.Z == Entries[i].Location.Z)
			{
				bExists = true;
				break;
			}
		}
		if (!bExists)
		{
			Entries.Add(MakeEntry(Crossing));
		}
	}
	// windows and doors (not the exit) of the house
	for (TObjectIterator<AFlatWindow> It; It; ++It)
	{
		if (!It->IsActorInitialized() || !IsInsideHouseArea(It->GetActorLocation()))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Window == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			const FBox Box = It->GetLocalBounds();
			const FVector Location = It->GetActorLocation();
			Entries.Add(MakeEntry(FVector(Location.X + (Box.Max.X + Box.Min.X) * 0.5f, Location.Y + (Box.Max.Y + Box.Min.Y) * 0.5f,
				Location.Z + (Box.Max.Z + Box.Min.Z) * 0.5f)));
			Entries.Last().Window = *It;
		}
	}
	for (TObjectIterator<AFlatDoor> It; It; ++It)
	{
		if (!It->IsActorInitialized() || !IsInsideHouseArea(It->GetActorLocation()) || It->ActorHasTag(TEXT("exit")))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Door == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			const FBox Box = It->GetLocalBounds();
			const FVector Location = It->GetActorLocation();
			Entries.Add(MakeEntry(FVector(Location.X + (Box.Min.X + Box.Max.X) * 0.5f, Location.Y + (Box.Max.Y + Box.Min.Y) * 0.5f,
				Location.Z + (Box.Max.Z + Box.Min.Z) * 0.5f)));
			Entries.Last().Door = *It;
		}
	}
	// important points, and barricade points
	for (TObjectIterator<AImportantPoint> It; It; ++It)
	{
		if (!It->IsActorInitialized() || It->ActorHasTag(TEXT("barricade")) || !IsInsideHouseArea(It->GetActorLocation()))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Point == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			Entries.Add(MakeEntry(It->GetActorLocation()));
			Entries.Last().Point = *It;
		}
	}
	for (TObjectIterator<AImportantPoint> It; It; ++It)
	{
		if (!It->IsActorInitialized() || !It->ActorHasTag(TEXT("barricade")) || !IsInsideHouseArea(It->GetActorLocation()))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Barricade == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			Entries.Add(MakeEntry(It->GetActorLocation()));
			Entries.Last().Barricade = *It;
		}
	}
	// hiding places
	for (TObjectIterator<AFlatBed> It; It; ++It)
	{
		if (!It->IsActorInitialized() || !IsInsideHouseArea(It->GetActorLocation()))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Bed == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			const FBox Box = It->GetLocalBounds();
			const FVector Location = It->GetActorLocation();
			Entries.Add(MakeEntry(FVector(Location.X + (Box.Max.X + Box.Min.X) * 0.5f, Location.Y + (Box.Max.Y + Box.Min.Y) * 0.5f,
				Location.Z + (Box.Max.Z + Box.Min.Z) * 0.5f)));
			Entries.Last().Bed = *It;
		}
	}
	for (TObjectIterator<AFlatCupboard> It; It; ++It)
	{
		if (!It->IsActorInitialized() || !IsInsideHouseArea(It->GetActorLocation()))
		{
			continue;
		}
		bool bKnown = false;
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			if (Entries[i].Cupboard == *It)
			{
				bKnown = true;
				break;
			}
		}
		if (!bKnown)
		{
			const FBox Box = It->GetLocalBounds();
			const FVector Location = It->GetActorLocation();
			Entries.Add(MakeEntry(FVector(Location.X + (Box.Min.X + Box.Max.X) * 0.5f, Location.Y + (Box.Min.Y + Box.Max.Y) * 0.5f,
				Location.Z + (Box.Min.Z + Box.Max.Z) * 0.5f)));
			Entries.Last().Cupboard = *It;
		}
	}
	// weights: crossings by how often the path crosses there, objects by visits
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		FTrapperEntry& Entry = Entries[i];
		if (!Entry.Point && !Entry.Barricade && !Entry.Door && !Entry.Window)
		{
			for (int32 k = 0; k < PathCrossings.Num(); k++)
			{
				if (Entry.Location.X == PathCrossings[k].Location.X && PathCrossings[k].Location.Y == Entry.Location.Y
					&& PathCrossings[k].Location.Z == Entry.Location.Z)
				{
					Entry.Probability = (float)PathCrossings[k].Count;
					break;
				}
			}
		}
		else
		{
			Entry.Probability = (float)Entry.VisitCount;
		}
	}
	MaxWeight = 0.f;
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		if (MaxWeight < Entries[i].Probability)
		{
			MaxWeight = Entries[i].Probability;
		}
	}
	if (0.f < MaxWeight)
	{
		for (int32 i = 0; i < Entries.Num(); i++)
		{
			Entries[i].Probability = Entries[i].Probability / MaxWeight;
		}
	}
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		Entries[i].TimeSinceVisit = 3600.f;
		Entries[i].bFlag = false;
	}
}

// FUN_140122590: a mantrap on the ground below Location
AFlatMantrap* ATrapper::SpawnMantrap(const FVector& Location)
{
	AFlatMantrap* Mantrap = Cast<AFlatMantrap>(GetWorld()->SpawnActor(mantrapClass, nullptr, nullptr, FActorSpawnParameters()));
	FHitResult Hit;
	const FVector Start(Location.X, Location.Y, Location.Z + 10.f);
	const FVector End(Location.X, Location.Y, Location.Z - 1000.f);
	FVector Position = Location;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_FlatStatic, FCollisionQueryParams::DefaultQueryParam))
	{
		const FBox Box = Mantrap->GetLocalBounds();
		Position = FVector(Hit.ImpactPoint.X, Hit.ImpactPoint.Y, Hit.ImpactPoint.Z - Box.Min.Z);
	}
	Mantrap->SetActorLocation(Position);
	Mantrap->SetByPlayer = 0;
	Mantrap->State = 0;
	Mantrap->StaticMeshComponent->SetStaticMesh(Mantrap->tmpActivatedStaticMesh);
	Mantrap->StorePlacement(0);
	Mantrap->bPlacedByTrapper = true;
	return Mantrap;
}

// FUN_140121E40: a camera on a ceiling more than 2 m away and 1.5 m higher, looking at Location. The search rays go
// around in 20 degree steps and up in 15 degree steps; a candidate is taken when the camera fits at the previously
// taken spot (as in the original, which never initializes the first one; a spot far below the level is used here)
AFlatCamera* ATrapper::SpawnCamera(const FVector& Location)
{
	AFlatCamera* Camera = Cast<AFlatCamera>(GetWorld()->SpawnActor(cameraClass, nullptr, nullptr, FActorSpawnParameters()));
	float BestDistance = -1.f;
	FVector Best(0.f, 0.f, -1000000.f);
	for (float Yaw = 0.f; Yaw < 360.f; Yaw += 20.f)
	{
		for (float Pitch = 0.f; Pitch < 90.f; Pitch += 15.f)
		{
			const FVector Direction = FRotator(Pitch, Yaw, 0.f).Vector();
			FHitResult Hit;
			const FVector Start(Location.X, Location.Y, Location.Z + 50.f);
			const FVector End = Start + Direction * 1000.f;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_FlatStatic, FCollisionQueryParams::DefaultQueryParam) || !Hit.GetActor())
			{
				continue;
			}
			if (Hit.GetActor()->GetClass()->IsChildOf(ABlockingVolume::StaticClass()))
			{
				continue;
			}
			if (!(0.95f < -Hit.ImpactNormal.Z))
			{
				continue;
			}
			const float Distance = FVector::Dist(Hit.Location, Location);
			if (200.f < HN::Dist2D(Hit.Location, Location) && (BestDistance < 0.f || BestDistance < Distance) && Location.Z + 150.f < Hit.Location.Z)
			{
				const FBox Box = Camera->GetLocalBounds();
				const FVector Position(Best.X, Best.Y, Best.Z - (Box.Max.Z + 3.f));
				FVector Look = FVector(Location.X - Best.X, Location.Y - Best.Y, 0.f).GetSafeNormal2D();
				Look.Z = -0.2f;
				Look = Look.GetSafeNormal();
				const FRotator LookRotation(0.f, Look.Rotation().Yaw, 0.f);
				FCollisionQueryParams Params;
				Params.AddIgnoredActor(Camera);
				TArray<FOverlapResult> Overlaps;
				const FCollisionShape Shape = Camera->GetRootPrimitive()->GetCollisionShape(0.f);
				if (!GetWorld()->OverlapMultiByChannel(Overlaps, Position, LookRotation.Quaternion(), ECC_FlatObject, Shape, Params))
				{
					BestDistance = Distance;
					Best = Hit.Location;
				}
			}
		}
	}
	if (BestDistance < 0.f)
	{
		Camera->Destroy();
		return nullptr;
	}
	const FBox Box = Camera->GetLocalBounds();
	Camera->SetActorLocation(FVector(Best.X, Best.Y, Best.Z - Box.Max.Z));
	Camera->Setup(Location);
	Camera->StorePlacement(0);
	Camera->bPlacedByTrapper = true;
	return Camera;
}

// FUN_1401211C0: looks for the narrowest passage through Location (16 rays at head height) and fills it with random
// barricade objects, every 40 units along it and up to 2 m high
bool ATrapper::SpawnBarricades(const FVector& Location)
{
	static int32 SpawnedBarricades = 0;
	const float HalfHeight = Human->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Base(Location.X, Location.Y, HalfHeight + Location.Z);
	bool bHit[16];
	FVector Points[16];
	for (int32 i = 0; i < 16; i++)
	{
		const float Angle = (float)i * 6.2831855f * 0.0625f;
		FHitResult Hit;
		const FVector End(Base.X + FMath::Cos(Angle) * 1000.f, Base.Y + FMath::Sin(Angle) * 1000.f, Base.Z);
		if (!GetWorld()->LineTraceSingleByChannel(Hit, Base, End, ECC_FlatStatic, FCollisionQueryParams()))
		{
			bHit[i] = false;
		}
		else
		{
			bHit[i] = true;
			Points[i] = FVector(Hit.Location.X, Hit.Location.Y, Hit.Location.Z - Human->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		}
	}
	int32 Pair = -1;
	float Width = 0.f;
	for (int32 i = 0; i < 8; i++)
	{
		if (bHit[i] && bHit[i + 8])
		{
			const float Distance = FVector::Dist(Points[i], Points[i + 8]);
			if (Pair < 0 || Distance < Width)
			{
				Pair = i;
				Width = Distance;
			}
		}
	}
	if (Pair < 0)
	{
		return true;
	}
	const FVector From = Points[Pair];
	const FVector Along = (Points[Pair + 8] - From).GetSafeNormal();
	for (float Height = 0.f; Height <= 200.f; Height += 40.f)
	{
		const float Z = Height + From.Z;
		for (float Offset = 0.f; Offset <= Width; Offset += 40.f)
		{
			const float X = Offset * Along.X + From.X;
			const float Y = Along.Y * Offset + From.Y;
			for (int32 Try = 0; Try < 6; Try++)
			{
				UClass* Class = barricadeClasses[FMath::Rand() % barricadeClasses.Num()];
				AFlatObject* Object = Cast<AFlatObject>(GetWorld()->SpawnActor(Class, nullptr, nullptr, FActorSpawnParameters()));
				SpawnedBarricades++;
				Object->bPlacedByTrapper = true;
				Object->GetRootPrimitive()->SetMobility(EComponentMobility::Movable);
				Object->SetActorRotation(FRotator(0.f, HN::RandomFloat(360.f), 0.f));
				// (the half sizes and the bounds center come from the box Origin -/+ BoxExtent, as in the original)
				const FBoxSphereBounds& Bounds = Object->GetRootPrimitive()->Bounds;
				const FVector Origin = Bounds.Origin;
				const FVector Extent = Bounds.BoxExtent;
				const float HalfX = ((Origin.X + Extent.X) - (Origin.X - Extent.X)) * 0.5f;
				const float HalfY = ((Origin.Y + Extent.Y) - (Origin.Y - Extent.Y)) * 0.5f;
				const float HalfZ = ((Origin.Z + Extent.Z) - (Origin.Z - Extent.Z)) * 0.5f;
				const FVector ObjectLocation = Object->GetActorLocation();
				const FVector CenterOffset(((Origin.X - Extent.X) + Origin.X + Extent.X) * 0.5f - ObjectLocation.X,
					((Origin.Y - Extent.Y) + Origin.Y + Extent.Y) * 0.5f - ObjectLocation.Y,
					((Origin.Z - Extent.Z) + Origin.Z + Extent.Z) * 0.5f - ObjectLocation.Z);
				bool bFree = false;
				FHitResult Hit;
				if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, Z), FVector(X, Y, Z - 1000.f), ECC_FlatDynamic, FCollisionQueryParams::DefaultQueryParam))
				{
					const FCollisionShape Shape = FCollisionShape::MakeBox(FVector(HalfX - 2.f, HalfY - 2.f, HalfZ - 2.f));
					FCollisionQueryParams Params;
					Params.AddIgnoredActor(Object);
					FHitResult SweepHit;
					const FVector SweepStart(Hit.Location.X, Hit.Location.Y, Hit.Location.Z + HalfZ * 2.f + 5.f);
					const FVector SweepEnd(Hit.Location.X, Hit.Location.Y, Hit.Location.Z + HalfZ * 2.f);
					bFree = !GetWorld()->SweepSingleByChannel(SweepHit, SweepStart, SweepEnd, FRotator::ZeroRotator.Quaternion(), ECC_FlatDynamic, Shape, Params);
					if (bFree)
					{
						Object->SetActorLocation(FVector(Hit.Location.X - CenterOffset.X, Hit.Location.Y - CenterOffset.Y, (Hit.Location.Z - CenterOffset.Z) + HalfZ));
					}
				}
				Object->FlatComponent->SetObjectType((EFlatObjectType::Type)Object->FlatComponent->objectType.GetValue());
				Object->SetMode(Object->mode);
				if (bFree)
				{
					Object->SetMode(EFlatObjectMode::FOM_Suspend);
					Object->bPlacedByTrapper = true;
					Object->StorePlacement(0);
					break;
				}
				Object->Destroy();
			}
		}
	}
	return true;
}

// FUN_14010F510: sets the traps for the next day where the player was most often
void ATrapper::PlaceTraps()
{
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		Entries[i].Trap = nullptr;
	}
	GetWorld()->ForceGarbageCollection(true);
	UpdateEntries();
	if (!(2.f < MaxWeight))
	{
		return;
	}
	// doors: a bucket or a mantrap in front, or a chair under the handle for doors used often
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		FTrapperEntry& Entry = Entries[i];
		if (Entry.Trap || !Entry.Door)
		{
			continue;
		}
		AFlatDoor* Door = Entry.Door;
		const float Probability = Entry.Probability;
		if ((Probability <= 0.4f && Entry.VisitCount < 3) || !Door->bCanBeChaired)
		{
			if (0.2f < Probability && !Door->linkLockChair && !Door->linkDoorBucket1 && !Door->linkDoorBucket2)
			{
				if (FMath::Rand() % 100 < 50)
				{
					AFlatTrapBucket* Bucket = Cast<AFlatTrapBucket>(GetWorld()->SpawnActor(doorBucketClass, nullptr, nullptr, FActorSpawnParameters()));
					int32 Part = 0;
					if (Entry.Door->doorPart2.staticMeshComponent->StaticMesh)
					{
						Part = FMath::Rand() % 2;
					}
					Bucket->AttachToDoor(Entry.Door, Part);
					Bucket->StorePlacement(0);
					Bucket->bPlacedByTrapper = true;
				}
				else
				{
					const FVector Direction = Entry.Door->GetOpenDirection();
					const FRotator DoorRotation = Entry.Door->GetActorRotation();
					const FVector DoorLocation = Entry.Door->GetActorLocation();
					const FVector Center = DoorRotation.RotateVector(Entry.Door->doorCenterPoint);
					const FVector Spot((DoorLocation.X + Center.X) - Direction.X * 40.f, (DoorLocation.Y + Center.Y) - Direction.Y * 40.f,
						((DoorLocation.Z + Center.Z) - Direction.Z * 40.f) + 5.f);
					Entry.Trap = SpawnMantrap(Spot);
				}
			}
		}
		else
		{
			if (Door->linkLockChair)
			{
				continue;
			}
			if (Door->linkDoorBucket1)
			{
				Door->linkDoorBucket1->Destroy();
			}
			if (Entry.Door->linkDoorBucket2)
			{
				Entry.Door->linkDoorBucket2->Destroy();
			}
			AFlatTrapChair* Chair = Cast<AFlatTrapChair>(GetWorld()->SpawnActor(chairClass, nullptr, nullptr, FActorSpawnParameters()));
			Chair->LockDoor(Door);
			Chair->StorePlacement(0);
			Chair->bPlacedByTrapper = true;
			Entry.Trap = Chair;
		}
	}
	// windows: boarded when used often, else a mantrap on the floor in front or behind
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		FTrapperEntry& Entry = Entries[i];
		AFlatWindow* Window = Entry.Window;
		if (!Window || Window->bBoarded)
		{
			continue;
		}
		const float Probability = Entry.Probability;
		if (0.4f < Probability || 2 < Entry.VisitCount)
		{
			Window->bBoarded = true;
			Window->boardedMeshComponent->SetVisibility(true, false);
			Window->boardedMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Window->FlatComponent->MarkPathDirty();
			Entry.Window->StorePlacement(0);
		}
		else if (0.2f < Probability && !Entry.Trap)
		{
			const float Side = FMath::Rand() % 2 < 1 ? 1.f : -1.f;
			FRotator Rotation = Entry.Window->GetActorRotation();
			Rotation.Yaw += 90.f;
			const FVector Forward = Rotation.Vector();
			const FRotator WindowRotation = Entry.Window->GetActorRotation();
			const FVector WindowLocation = Entry.Window->GetActorLocation();
			const FVector Center = WindowRotation.RotateVector(Entry.Window->windowCenterPoint);
			const FVector Start(WindowLocation.X + Center.X + Forward.X * 80.f * Side, WindowLocation.Y + Center.Y + Forward.Y * 80.f * Side,
				WindowLocation.Z + Center.Z + Forward.Z * 80.f * Side);
			FHitResult Hit;
			const FVector End(Start.X, Start.Y, Start.Z - 500.f);
			if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_FlatStatic, FCollisionQueryParams::DefaultQueryParam))
			{
				AFlatObject* Floor = Cast<AFlatObject>(Hit.GetActor());
				if (Floor && Floor->FlatComponent->objectType == EFlatObjectType::FOT_StaticBig)
				{
					Entry.Trap = SpawnMantrap(Hit.ImpactPoint);
					Entry.Trap->StorePlacement(0);
				}
			}
		}
	}
	// other spots used often: a mantrap or a camera
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		FTrapperEntry& Entry = Entries[i];
		if (!Entry.Trap && 0.5f < Entry.Probability && !Entry.Window && !Entry.Door && !Entry.Bed && !Entry.Cupboard)
		{
			if (FMath::Rand() % 100 < 50)
			{
				Entry.Trap = SpawnMantrap(Entry.Location);
			}
			else
			{
				Entry.Trap = SpawnCamera(Entry.Location);
			}
			if (Entry.Trap)
			{
				Entry.Trap->StorePlacement(0);
			}
		}
	}
	// barricades
	for (int32 i = 0; i < Entries.Num(); i++)
	{
		FTrapperEntry& Entry = Entries[i];
		if ((0.4f < Entry.Probability || 5 < Entry.VisitCount) && Entry.Barricade)
		{
			SpawnBarricades(Entry.Barricade->GetActorLocation());
		}
	}
}

// ============================================================================================ AUltravioletDecal

// 0xFFFA0 (the arrow is set up like the engine's ADecalActor)
AUltravioletDecal::AUltravioletDecal(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	DecalComponent = ObjectInitializer.CreateDefaultSubobject<UDecalComponent>(this, TEXT("DecalComponent"));
	RootComponent = DecalComponent;
	SpriteComponent = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UBillboardComponent>(this, TEXT("SpriteComponent"));
	if (SpriteComponent)
	{
		SpriteComponent->AttachTo(RootComponent);
	}
	ArrowComponent = ObjectInitializer.CreateEditorOnlyDefaultSubobject<UArrowComponent>(this, TEXT("ArrowComponent"));
	if (ArrowComponent)
	{
		ArrowComponent->bTreatAsASprite = true;
		ArrowComponent->ArrowSize = 1.f;
		ArrowComponent->ArrowColor = FColor(80, 80, 200, 255);
		ArrowComponent->AttachParent = DecalComponent;
		ArrowComponent->bAbsoluteScale = true;
		ArrowComponent->bIsScreenSizeScaled = true;
	}
	Human = nullptr;
	Material = nullptr;
}

// FUN_14010DEF0
void AUltravioletDecal::BeginPlay()
{
	Super::BeginPlay();
	Material = DecalComponent->CreateDynamicMaterialInstance();
	Human = HN::FindHuman();
}

// FUN_14013AE00
void AUltravioletDecal::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Human || !Human->UltravioletComponent->bVisible)
	{
		Material->SetScalarParameterValue(TEXT("LightRadius"), 0.f);
		Material->SetVectorParameterValue(TEXT("LightLocation"), FLinearColor(FVector(-99999.f, -99999.f, -99999.f)));
		return;
	}
	UPointLightComponent* Light = Human->UltravioletComponent;
	Material->SetScalarParameterValue(TEXT("LightRadius"), Light->AttenuationRadius);
	Material->SetVectorParameterValue(TEXT("LightLocation"), FLinearColor(Light->GetComponentLocation()));
}

// ============================================================================================ AWindowDebris

// 0x100140
AWindowDebris::AWindowDebris(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	LifeTime = 0.f;
}

// FUN_14010DF30
void AWindowDebris::BeginPlay()
{
	Super::BeginPlay();
	LifeTime = 1.5f;
}

// FUN_14013AF70
void AWindowDebris::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (0.f < LifeTime)
	{
		LifeTime = LifeTime - DeltaSeconds;
		if (LifeTime <= 0.f)
		{
			Destroy();
		}
	}
}
