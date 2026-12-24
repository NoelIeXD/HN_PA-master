// Components of the HelloNeighbour module. Comments give the member offsets of the original Win64 build.

#pragma once

#include "HNTypes.h"
#include "FlatComponents.generated.h"

class AFlatObject;
class AHuman;
class APathManager;

// Gameplay data every interactive object carries (hand sockets, size class, inventory icon, use points, step sound) and
// its footprint on the Neighbor's path grid: the cells it occupies are re-evaluated when the object moves.
UCLASS(ClassGroup = HelloNeighbour, meta = (BlueprintSpawnableComponent))
class UFlatComponent : public UActorComponent
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	FString LeftSocket;                                            // 0xc0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	FString RightSocket;                                           // 0xd0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	TEnumAsByte<EFlatObjectType::Type> objectType;                 // 0xe0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	UTexture* itemIcon;                                            // 0xe8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	TArray<FActionPoint> actionPoints;                             // 0xf0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	bool bMultiActionPoiunts;                                      // 0x100 (sic)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatComponent)
	USoundCue* stepSound;                                          // 0x108

	// ---- not reflected ----------------------------------------------------------------------------------------------
	virtual void InitializeComponent() override;                   // FUN_14011D550
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; // FUN_140144C10

	// Sets the size class and the matching collision setup of the owner's root primitive (FUN_140130AF0)
	void SetObjectType(EFlatObjectType::Type NewType);
	// Whether the object blocks the Neighbor's path grid; clearing it frees the cells it occupied (FUN_140130F80)
	void SetAffectsPath(bool bAffects);
	// The pattern the original repeats after every state change of a passage or obstacle
	void MarkPathDirty() { if (bAffectsPath) { bDirty = true; bStampTime = true; bForceUpdate = true; } }
	AFlatObject* GetFlatOwner() const;                             // FUN_140119A70

	APathManager* PathManager;                                     // 0x110
	bool bAffectsPath;                                             // 0x118
	FTransform LastTransform;                                      // 0x120
	bool bMoved;                                                   // 0x150
	TArray<FIntVector> Cells;                                      // 0x158
	bool bDirty;                                                   // 0x168
	bool bHeld;                                                    // 0x169
	bool bStampTime;                                               // 0x16a
	bool bForceUpdate;                                             // 0x16b
};

// The player's inventory: four slots
UCLASS(ClassGroup = HelloNeighbour, meta = (BlueprintSpawnableComponent))
class UInventoryComponent : public UActorComponent
{
	GENERATED_UCLASS_BODY()

	virtual void InitializeComponent() override;                   // FUN_14011D570

	// A free slot while fewer than three are used, else -1 (FUN_140119AB0)
	int32 GetFreeSlot() const;

	TArray<AFlatObject*> Items;                                    // 0xc0
};

// The player's left hand: shows a small object taken out of the inventory (or puts it back) and drops it
UCLASS(ClassGroup = HelloNeighbour, meta = (BlueprintSpawnableComponent))
class ULeftHandleComponent : public UActorComponent
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = LeftHandleComponent)
	float keepHeight;                                              // 0xc0

	virtual void InitializeComponent() override;                   // FUN_14011D5A0
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; // FUN_140145120

	// Takes an object in the hand (FUN_14011ADC0)
	void TakeObject(AFlatObject* InObject);
	// Lets the object go: back into inventory slot Slot when bToInventory, else drops it in front of the player,
	// locking a door with it when it is a chair held against a closed door (FUN_140116E20)
	void DropObject(bool bToInventory, int32 Slot);

	AHuman* Human;                                                 // 0xc8
	AFlatObject* Object;                                           // 0xd0
	int32 State;                                                   // 0xd8: 0 empty, 1 raising, 2..4 shown, 5..6 to inventory
	float Distance;                                                // 0xdc
	float BobPhase;                                                // 0xe0
	float WavePhase;                                               // 0xe4
	float WaveAmplitude;                                           // 0xe8
	float HeightOffset;                                            // 0xec
	int32 InventorySlot;                                           // 0xf0
};

// The player's right hand: carries or drags medium and large objects
UCLASS(ClassGroup = HelloNeighbour, meta = (BlueprintSpawnableComponent))
class URightHandleComponent : public UActorComponent
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = RightHandleComponent)
	float keepHeight;                                              // 0xc0

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = RightHandleComponent)
	float carrySpeed;                                              // 0xc4

	UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = RightHandleComponent)
	float pushGapDistance;                                         // 0xc8

	virtual void InitializeComponent() override;                   // FUN_14011D610
	virtual void TickComponent(float DeltaTime, enum ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override; // FUN_140145E90

	AHuman* Human;                                                 // 0xd0
	AFlatObject* Object;                                           // 0xd8
	TArray<AActor*> IgnoredActors;                                 // 0xe0
	float SavedMaxWalkSpeed;                                       // 0xf0
	FVector HoldOffset;                                            // 0xf4
};

// Marks traps (camera, mantrap, door bucket, trap chair); counts how often the trap went off
UCLASS(ClassGroup = HelloNeighbour, meta = (BlueprintSpawnableComponent))
class UTrapComponent : public UActorComponent
{
	GENERATED_UCLASS_BODY()

	int32 TriggerCount;                                            // 0xc0
};

// Path following of the Neighbor
UCLASS()
class USosedPathComponent : public UPathFollowingComponent
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(Transient)
	UCharacterMovementComponent* characterMovement;                // 0x228

	// Keeps the character movement of the moved pawn (0x130590)
	virtual void SetMovementComponent(UNavMovementComponent* MoveComp) override;
};

// Navigation area of jump links
UCLASS()
class UNavArea_Jump : public UNavArea
{
	GENERATED_UCLASS_BODY()
};

// Navigation area of window links
UCLASS()
class UNavArea_Window : public UNavArea
{
	GENERATED_UCLASS_BODY()
};
