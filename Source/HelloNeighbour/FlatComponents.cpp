// Components - port of the decompiled code (function addresses are RVAs of HelloNeighbour-Win64-Shipping.exe).
// The hand components' TickComponent / TakeObject / DropObject live in HumanHands.cpp.

#include "HelloNeighbour.h"
#include "FlatComponents.h"
#include "FlatObject.h"
#include "Characters.h"
#include "PathManager.h"

// ============================================================================================ UFlatComponent

// FUN_140108010
UFlatComponent::UFlatComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	bWantsInitializeComponent = true;
	LeftSocket = TEXT("nailpuller");
	RightSocket = TEXT("nailpuller");
	objectType = EFlatObjectType::FOT_Special;
	itemIcon = nullptr;
	bMultiActionPoiunts = false;
	stepSound = nullptr;

	PathManager = nullptr;
	bAffectsPath = false;
	LastTransform = FTransform::Identity;
	bMoved = true;
	bDirty = false;
	bHeld = false;
	bStampTime = false;
	bForceUpdate = false;
}

// FUN_140119A70
AFlatObject* UFlatComponent::GetFlatOwner() const
{
	return Cast<AFlatObject>(GetOwner());
}

// FUN_14011D550
void UFlatComponent::InitializeComponent()
{
	Super::InitializeComponent();
	PathManager = HN::FindPathManager();
}

// FUN_140144C10: keeps the path grid in step with the object. Cells are only recomputed when the object was moved and
// is not held; the union of the old and new cells is handed to the path manager.
void UFlatComponent::TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!PathManager || PathManager->BuildStep < 4)
	{
		return;
	}
	AFlatObject* Owner = GetFlatOwner();
	if (bHeld)
	{
		bHeld = Owner->mode == EFlatObjectMode::FOM_HandleHuman || Owner->mode == EFlatObjectMode::FOM_HandleSosed;
		if (!bHeld)
		{
			bDirty = true;
		}
	}
	if (bDirty)
	{
		bDirty = false;
		bMoved = false;
		LastTransform = Owner->GetTransform();
		if (bStampTime)
		{
			PathManager->LastChangeTime = PathManager->GetWorld()->GetTimeSeconds();
			bStampTime = false;
		}
		TArray<FIntVector> NewCells;
		TInlineComponentArray<UPrimitiveComponent*> Primitives;
		Owner->GetComponents(Primitives);
		for (UPrimitiveComponent* Primitive : Primitives)
		{
			PathManager->GetPrimitiveCells(Primitive, NewCells);
		}
		bool bSame = NewCells.Num() == Cells.Num() && !bForceUpdate;
		for (int32 i = 0; bSame && i < NewCells.Num(); i++)
		{
			bSame = NewCells[i] == Cells[i];
		}
		if (!bSame)
		{
			TArray<FIntVector> Changed = Cells;
			Cells = NewCells;
			for (const FIntVector& Cell : NewCells)
			{
				Changed.AddUnique(Cell);
			}
			PathManager->UpdateCells(Changed);
		}
		bForceUpdate = false;
		if (Owner->mode == EFlatObjectMode::FOM_HandleHuman || Owner->mode == EFlatObjectMode::FOM_HandleSosed)
		{
			bHeld = true;
		}
	}
	if (!bHeld && bAffectsPath)
	{
		if (!bMoved && Owner->GetTransform().Equals(LastTransform, 0.0001f))
		{
			return;
		}
		LastTransform = Owner->GetTransform();
		bDirty = true;
	}
}

// FUN_140130AF0: collision profile of each size class. FlatDynamic/FlatStatic/FlatObject/Pawn block by default, the
// Neighbor and view channels are ignored; static classes become WorldStatic, special objects set themselves up.
void UFlatComponent::SetObjectType(EFlatObjectType::Type NewType)
{
	objectType = NewType;
	AFlatObject* Owner = GetFlatOwner();
	UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Owner->GetComponentByClass(UPrimitiveComponent::StaticClass()));
	Prim->SetMobility(EComponentMobility::Movable);
	Prim->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObject, ECR_Block);
	Prim->SetCollisionResponseToChannel(ECC_Action, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_FlatObjectReserve, ECR_Ignore);
	Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Prim->bReceivesDecals = false;
	switch (objectType)
	{
	case EFlatObjectType::FOT_Small:
		Prim->SetMobility(EComponentMobility::Movable);
		Prim->SetSimulatePhysics(true);
		SetAffectsPath(false);
		Prim->SetCollisionResponseToChannel(ECC_FlatDynamic, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_FlatObjectReserve, ECR_Block);
		Prim->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		break;
	case EFlatObjectType::FOT_Medium:
		Prim->SetMobility(EComponentMobility::Movable);
		Prim->SetSimulatePhysics(true);
		SetAffectsPath(true);
		Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		Prim->SetCollisionResponseToChannel(ECC_FlatObjectReserve, ECR_Block);
		break;
	case EFlatObjectType::FOT_Large:
		Prim->SetMobility(EComponentMobility::Movable);
		Prim->SetSimulatePhysics(false);
		SetAffectsPath(true);
		Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		break;
	case EFlatObjectType::FOT_StaticBig:
		Prim->SetMobility(EComponentMobility::Static);
		Prim->SetCollisionObjectType(ECC_WorldStatic);
		Prim->SetSimulatePhysics(false);
		SetAffectsPath(false);
		Prim->SetCollisionResponseToChannel(ECC_Sosed, ECR_Block);
		Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		Prim->bReceivesDecals = true;
		break;
	case EFlatObjectType::FOT_StaticSmall:
		Prim->SetMobility(EComponentMobility::Static);
		Prim->SetCollisionObjectType(ECC_WorldStatic);
		Prim->SetSimulatePhysics(false);
		SetAffectsPath(true);
		Prim->SetCollisionResponseToChannel(ECC_FlatStatic, ECR_Ignore);
		Prim->SetCollisionResponseToChannel(ECC_ViewHuman, ECR_Block);
		break;
	case EFlatObjectType::FOT_Special:
		GetFlatOwner()->SetupSpecialCollision();
		break;
	}
	Prim->MarkRenderStateDirty();
	GetFlatOwner()->OnObjectTypeSet();
}

// FUN_140130F80
void UFlatComponent::SetAffectsPath(bool bAffects)
{
	bAffectsPath = bAffects;
	bDirty = false;
	bMoved = true;
	if (Cells.Num() > 0)
	{
		PathManager->UpdateCells(Cells);
		Cells.RemoveAt(0, Cells.Num(), true);
	}
}

// ============================================================================================ UInventoryComponent

// FUN_140108260
UInventoryComponent::UInventoryComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsInitializeComponent = true;
}

// FUN_14011D570
void UInventoryComponent::InitializeComponent()
{
	Super::InitializeComponent();
	Items.SetNumZeroed(4);
}

// ============================================================================================ hands

// FUN_1401082C0
ULeftHandleComponent::ULeftHandleComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	bWantsInitializeComponent = true;
	keepHeight = -20.f;
	Human = nullptr;
	Object = nullptr;
	State = 0;
	Distance = 0.f;
	BobPhase = 0.f;
	WavePhase = 0.f;
	WaveAmplitude = 0.f;
	HeightOffset = 0.f;
	InventorySlot = 0;
}

// FUN_14011D5A0
void ULeftHandleComponent::InitializeComponent()
{
	Super::InitializeComponent();
	Human = Cast<AHuman>(GetOwner());
}

// FUN_140108380
URightHandleComponent::URightHandleComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	bWantsInitializeComponent = true;
	keepHeight = -20.f;
	carrySpeed = 100.f;
	pushGapDistance = 70.f;
	Human = nullptr;
	Object = nullptr;
	SavedMaxWalkSpeed = 0.f;
	HoldOffset = FVector::ZeroVector;
}

// FUN_14011D610
void URightHandleComponent::InitializeComponent()
{
	Super::InitializeComponent();
	Human = Cast<AHuman>(GetOwner());
}

// FUN_140108400 (its BeginPlay and TickComponent only call the parent)
UTrapComponent::UTrapComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;
	bWantsBeginPlay = true;
	TriggerCount = 0;
}

// ============================================================================================ USosedPathComponent

USosedPathComponent::USosedPathComponent(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	characterMovement = nullptr;
}

// 0x130590
void USosedPathComponent::SetMovementComponent(UNavMovementComponent* MoveComp)
{
	Super::SetMovementComponent(MoveComp);
	characterMovement = Cast<UCharacterMovementComponent>(MovementComp);
}

// ============================================================================================ nav areas

// FUN_140108320
UNavArea_Jump::UNavArea_Jump(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AreaFlags |= 1 << ENavAreaFlag::NAF_Jump;
}

// FUN_140108350
UNavArea_Window::UNavArea_Window(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AreaFlags |= 1 << ENavAreaFlag::NAF_Window;
}
