// Interactive objects ("Flat" objects): doors, windows, furniture, switches, traps and everything the player or the
// Neighbor picks up. Comments give the member offsets of the original Win64 build; the virtual functions keep the
// original vtable order (slots 163..176).

#pragma once

#include "HNTypes.h"
#include "FlatComponents.h"
#include "FlatObject.generated.h"

class AHuman;
class ASosed;
class ATrapper;
class AFlatDoor;
class AFlatBulb;
class AFlatTrapBucket;
class AFlatChair;

// Base of every interactive object
UCLASS()
class AFlatObject : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	USoundCue* carrySound;                                         // 0x2f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	USoundCue* collisionSound;                                     // 0x2f8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	UFlatComponent* FlatComponent;                                 // 0x300

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	FRotator handleRotation;                                       // 0x308

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	FVector handleLocation;                                        // 0x314

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	bool crashGlass;                                               // 0x320

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	TEnumAsByte<EFlatObjectMode::Type> mode;                       // 0x321

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatObject)
	UProjectileMovementComponent* ProjectileComponent;             // 0x328

	UFUNCTION(BlueprintCallable, Category = FlatObject)
	void BlupOnHit(AActor* pSelfActor, AActor* pOtherActor, FVector normalImpulse, const FHitResult& hit);

	UFUNCTION(BlueprintCallable, Category = FlatObject)
	void SetMode(TEnumAsByte<EFlatObjectMode::Type> modeVal);

	// ---- not reflected ----------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;                             // 0x10CFC0
	virtual void Tick(float DeltaSeconds) override;                // 0x1347F0

	virtual void SaveState(FArchive& Ar);                          // slot 163
	virtual void LoadState(FArchive& Ar);                          // slot 164
	virtual void OnSwitch(int32 State) {}                          // slot 165: a switcher linked to the object changed
	virtual void SetupSpecialCollision() {}                        // slot 166: collision of FOT_Special objects
	virtual void RemoveObject();                                   // slot 167
	virtual void OnObjectTypeSet() {}                              // slot 168: end of UFlatComponent::SetObjectType
	virtual void OnHitActor(AActor* Other, const FVector& NormalImpulse, const FHitResult& Hit) {}        // slot 169
	virtual void OnHitHuman(AHuman* Human, const FVector& NormalImpulse, const FHitResult& Hit) {}        // slot 170
	virtual void OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit) {} // slot 171
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) {}   // slot 172
	virtual void StoreSpecificPlacement(int32 Slot) {}             // slot 173
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) {} // slot 174
	virtual int8 GetSpecificPlacementState(int32 Slot) const { return 1; } // slot 175

	// Remembers where the object is: slot 0 the level placement (stored in every slot from Slot on), slot 1 where the
	// Neighbor last saw it in order (0x12D510)
	void StorePlacement(int32 Slot);
	// -1 moved away (more than 5 m or another mode), 0 slightly moved, 1 in place (within 1 m) (0x1124C0)
	int8 GetPlacementState(int32 Slot) const;
	// Puts the object back where StorePlacement saw it; bInstant snaps doors, drawers... at once (FUN_14012F2B0)
	void RestorePlacement(int32 Slot, bool bInstant);
	UPrimitiveComponent* GetRootPrimitive() const;                 // FUN_14011AA70
	// Box of the root primitive's bounds, relative to the actor location (FUN_140119E90)
	FBox GetLocalBounds() const;
	// Fastest of the last three tick velocities and the current one (FUN_14011A860)
	FVector GetPeakVelocity() const;
	// Index of the use point closest to Location (2D), -1 without use points (FUN_14010EBB0)
	int32 GetNearestActionPoint(const FVector& Location);
	// World location of a use point; the actor location for -1 (FUN_14010E810)
	FVector GetActionPointLocation(int32 Index);

	bool bPlacedByTrapper;                                         // 0x330
	bool bLoudOnNextHit;                                           // 0x331
	FVector LastLocation;                                          // 0x338
	float CarryNoiseTimer;                                         // 0x344
	FVector PlacementLocation[2];                                  // 0x348
	FRotator PlacementRotation[2];                                 // 0x360
	FVector PlacementCenter[2];                                    // 0x378
	TEnumAsByte<EFlatObjectMode::Type> PlacementMode[2];           // 0x390
	float SightTimer;                                              // 0x394
	ASosed* Sosed;                                                 // 0x398
	bool bRemoved;                                                 // 0x3a0
	FVector VelocityHistory[3];                                    // 0x3a4
	float HitTimer;                                                // 0x3c8
	TArray<AFlatObject*> HitObjects;                               // 0x3d0
};

// Objects whose root is a static mesh
UCLASS()
class AFlatStaticMesh : public AFlatObject
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatStaticMesh)
	UStaticMeshComponent* StaticMeshComponent;                     // 0x3e0
};

// Objects switched on and off (radio, alarm clock, binoculars, flashlight, ultraviolet lamp)
UCLASS()
class AFlatInteractive : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	virtual void BeginPlay() override;                             // 0x10CDD0
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x1238B0
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127380
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1277F0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x1242F0
	virtual void OnActiveChanged(bool bNewActive) {}               // slot 176

	bool bActive;                                                  // 0x3e8
	bool bOnlyInHand;                                              // 0x3e9: switches off when not held
	bool PlacementActive[2];                                       // 0x3ea
};

UCLASS()
class AFlatAlarmClock : public AFlatInteractive
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatAlarmClock)
	UAudioComponent* AudioComponent;                               // 0x3f0

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatAlarmClock)
	USoundCue* ClockSound;                                         // 0x3f8

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatAlarmClock)
	USoundCue* AlarmSound;                                         // 0x400

	virtual void BeginPlay() override;                             // 0x10C8B0
	virtual void Tick(float DeltaSeconds) override;                // 0x133150
	virtual void OnActiveChanged(bool bNewActive) override;        // 0x1261C0

	float AlarmTimer;                                              // 0x408
};

UCLASS()
class AFlatBed : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	virtual void OnObjectTypeSet() override;                       // FUN_140123F10
};

UCLASS()
class AFlatBinoculars : public AFlatInteractive
{
	GENERATED_UCLASS_BODY()

	virtual void BeginPlay() override;                             // 0x10C8E0
	virtual void Tick(float DeltaSeconds) override;                // 0x1331E0
	virtual void OnActiveChanged(bool bNewActive) override;        // 0x126220

	int32 ZoomState;                                               // 0x3f0: 1 zooming in, 2 zoomed, 3 zooming out, 4 off
	AHuman* Human;                                                 // 0x3f8
	float SavedFOV;                                                // 0x400
	float ZoomTimer;                                               // 0x404
};

UCLASS()
class AFlatBread : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatBread)
	UClass* breadSliceClass;                                       // 0x3e8
};

// Light bulb: lit when screwed in (Fixed) and powered by a switcher
UCLASS()
class AFlatBulb : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatBulb)
	UPointLightComponent* pointLightComponent;                     // 0x3e8

	virtual void BeginPlay() override;                             // 0x10C920
	virtual void OnSwitch(int32 State) override;                   // 0x1233C0
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x1237E0

	bool bPowered;                                                 // 0x3f0
};

UCLASS()
class AFlatBulbHolder : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatBulbHolder)
	AFlatBulb* linkBulb;                                           // 0x3e8

	virtual void OnSwitch(int32 State) override;                   // 0x123400

	bool bPowered;                                                 // 0x3f0
};

// Camera trap: alerts the Neighbor when it sees the player inside the house
UCLASS()
class AFlatCamera : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatCamera)
	USoundCue* detectSound;                                        // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatCamera)
	UTrapComponent* TrapComponent;                                 // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatCamera)
	UParticleSystemComponent* SmokeComponent;                      // 0x3f8

	virtual void BeginPlay() override;                             // 0x10C970
	virtual void Tick(float DeltaSeconds) override;                // 0x133320
	virtual void SetupSpecialCollision() override;                 // 0x127B50
	virtual void OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit) override; // 0x125180
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127280
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1275E0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124220

	// Mounts the camera looking at Target (FUN_14010AE00)
	void Setup(const FVector& Target);

	AHuman* Human;                                                 // 0x400
	ATrapper* Trapper;                                             // 0x408
	int32 State;                                                   // 0x410: 0 watching, 1 broken
	FVector Direction;                                             // 0x414
	float Timer;                                                   // 0x420
	bool bDetected;                                                // 0x424
	bool PlacementActive[2];                                       // 0x425
};

// Chair: can be wedged under a door handle to lock the door
UCLASS()
class AFlatChair : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatChair)
	AFlatDoor* linkLockDoor;                                       // 0x3e8

	virtual void RemoveObject() override;                          // 0x116780
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x123810
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x1272B0
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x127630
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124250

	// Wedges the chair under the door's handle (FUN_140120A80)
	void LockDoor(AFlatDoor* Door);

	AFlatDoor* PlacementDoor[2];                                   // 0x3f0
};

// Drawers and doors of cupboards, fridges, nightstands
UCLASS()
class AFlatStand : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatStand)
	FStandPart standPart1;                                         // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatStand)
	FStandPart standPart2;                                         // 0x408

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatStand)
	FStandPart standPart3;                                         // 0x428

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatStand)
	FStandPart standPart4;                                         // 0x448

	virtual void BeginPlay() override;                             // 0x10D460
	virtual void Tick(float DeltaSeconds) override;                // 0x135070
	virtual void OnObjectTypeSet() override;                       // 0x123D30
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127430
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1278E0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124390

	FStandPart& GetPart(int32 Index);
	int32 GetPartCount() const;                                    // FUN_14011A750
	// Which part's mesh a component is, or -1 (FUN_14011A700)
	int32 GetPartIndex(UPrimitiveComponent* Component) const;
	void InitParts();                                              // FUN_140149D20
	void SetPartOpened(int32 Index);                               // FUN_140128920
	void SetPartClosed(int32 Index);                               // FUN_140114040

	int32 PartState[4];                                            // 0x468: 0 open, 1 closed, 2 opening, 3 closing
	FVector PartClosedLocation[4];                                 // 0x478
	FRotator PartClosedRotation[4];                                // 0x4a8
	bool PlacementClosed[2][4];                                    // 0x4d8
};

UCLASS()
class AFlatCupboard : public AFlatStand
{
	GENERATED_UCLASS_BODY()

	// Within 30 units of the cupboard (2D): the player can hide (FUN_140112020)
	bool IsInside(const FVector& Point) const;
};

// Door with one or two wings, optional key codes, chair lock and bucket traps
UCLASS()
class AFlatDoor : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	TEnumAsByte<EFlatDoorType::Type> doorType;                     // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	FDoorPart doorPart1;                                           // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	FDoorPart doorPart2;                                           // 0x410

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	TArray<FString> keyCodes;                                      // 0x430

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	USoundCue* creakSound;                                         // 0x440

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	USoundCue* openSound;                                          // 0x448

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	USoundCue* lockedSound;                                        // 0x450

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	FVector doorHandlePoint;                                       // 0x458

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	FVector doorCenterPoint;                                       // 0x464

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	AFlatChair* linkLockChair;                                     // 0x470

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	AFlatTrapBucket* linkDoorBucket1;                              // 0x478

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	AFlatTrapBucket* linkDoorBucket2;                              // 0x480

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatDoor)
	bool bCanBeChaired;                                            // 0x488

	virtual void BeginPlay() override;                             // 0x10CB10
	virtual void Tick(float DeltaSeconds) override;                // 0x133890
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x1272F0
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1276F0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124280
	virtual void OnKeyApplied(const FString& Code) {}              // slot 176
	virtual void OnOpenedByPlayer(int32 Index) {}                  // not in the original (AFlatHiDoor's win screen)

	FDoorPart& GetPart(int32 Index) { return Index == 0 ? doorPart1 : doorPart2; }
	const FDoorPart& GetPart(int32 Index) const { return Index == 0 ? doorPart1 : doorPart2; }
	int32 GetPartCount() const;
	// Starts opening one wing; bBySosed: no noise alert (0x128420)
	void OpenPart(int32 Index, bool bBySosed);
	float GetPartOpenYaw(int32 Index) const;                       // FUN_14011A630
	void SetPartClosed(int32 Index);                               // FUN_140113EC0
	void SetPartOpened(int32 Index);                               // FUN_140128750
	void SetPartOpenAlpha(int32 Index, float Alpha);               // FUN_140130E30
	// Applies a key code; true when it is one of keyCodes and was not applied yet (FUN_14010BB60)
	bool ApplyKeyCode(const FString& Code);
	// A chair, a missing key or the round's freeze keeps the door shut (FUN_140120270)
	bool IsLocked() const;
	// Horizontal direction in which wing 1 swings open (FUN_140119B20)
	FVector GetOpenDirection() const;
	// Is Point on the side the door opens to (FUN_140111E00)
	bool IsPointInFront(const FVector& Point) const;

	int32 PartState[2];                                            // 0x48c (stride 8): 0 closing, 1 closed, 3 opening, 4 open
	bool PartBySosed[2];                                           // 0x490 (stride 8)
	TArray<FString> AppliedKeys;                                   // 0x4a0
	bool PlacementClosed[2][2];                                    // 0x4b0
	bool bFrozen;                                                  // 0x4b4: round tag *_door_freeze
};

// The exit door: covers over its locks come off as their key codes are applied
UCLASS()
class AFlatHiDoor : public AFlatDoor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatHiDoor)
	FHiDoorCover cover1;                                           // 0x4b8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatHiDoor)
	FHiDoorCover cover2;                                           // 0x4d0

	// Not in the original game: the game's unused win screen (bpWinWidget, "Красавчик!") comes up when the player
	// opens this door (only possible once all its key codes are applied). Off by default, as in the original.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatHiDoor)
	bool bShowWinScreen;

	// The widget shown (none: /Game/bpWinWidget)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatHiDoor)
	TSubclassOf<class UUserWidget> winWidgetClass;

	virtual void OnKeyApplied(const FString& Code) override;       // 0x123580
	virtual void OnOpenedByPlayer(int32 Index) override;           // not in the original
	void UpdateCovers();                                           // FUN_140147B30

	UPROPERTY(Transient)
	class UUserWidget* WinWidget;                                  // not in the original
};

UCLASS()
class AFlatPlayerDoor : public AFlatDoor
{
	GENERATED_UCLASS_BODY()
};

UCLASS()
class AFlatFlashlight : public AFlatInteractive
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatFlashlight)
	USpotLightComponent* SpotlightComponent;                       // 0x3f0

	virtual void BeginPlay() override;                             // FUN_14010CDA0
	virtual void Tick(float DeltaSeconds) override;                // FUN_140133CE0
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x123840
	virtual void OnActiveChanged(bool bNewActive) override;        // 0x1262B0
	void UpdateLight();                                            // FUN_1401478D0

	AHuman* Human;                                                 // 0x3f8
	TEnumAsByte<EFlatObjectMode::Type> CachedMode;                 // 0x400
};

// Small bell: makes noise when it moves
UCLASS()
class AFlatJingle : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatJingle)
	USoundCue* DingSound;                                          // 0x3e8

	virtual void SetupSpecialCollision() override;                 // FUN_140127E30

	// Used by the player: tells the Neighbor ("Jingle") and rings as a Loud noise at the nearest use point
	// (FUN_140116950)
	void Ring();
};

UCLASS()
class AFlatKey : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatKey)
	FString keyCode;                                               // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatKey)
	float actionTime;                                              // 0x3f8
};

UCLASS()
class AFlatMantrap : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMantrap)
	UStaticMesh* deactivatedStaticMesh;                            // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMantrap)
	UStaticMesh* tmpActivatedStaticMesh;                           // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMantrap)
	UTrapComponent* TrapComponent;                                 // 0x3f8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMantrap)
	USoundCue* attackSound;                                        // 0x400

	virtual void BeginPlay() override;                             // 0x10CE00
	virtual void Tick(float DeltaSeconds) override;                // 0x133D20
	virtual void SetupSpecialCollision() override;                 // 0x127C30
	virtual void OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit) override; // 0x125260
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x1273B0
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x127810
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124320

	// Closes on a character; bBySosed: the Neighbor stepped in, no alert (FUN_14010C2F0)
	void Snap(bool bBySosed);
	bool IsCharacterInside(ACharacter* Character) const;           // FUN_140111A60

	int32 State;                                                   // 0x408: 0 armed, 1 sprung by an object, 2 closed on someone
	AHuman* Human;                                                 // 0x410
	ASosed* Sosed;                                                 // 0x418
	int32 SetByPlayer;                                             // 0x420: 1 when armed by the player (catches the Neighbor)
	bool PlacementArmed[2];                                        // 0x424
	int32 PlacementSetByPlayer[2];                                 // 0x428
};

// Something that moves between a closed and an open transform when its switcher is used (garage door, shelf...)
UCLASS()
class AFlatMechanic : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMechanic)
	FVector deltaLocation;                                         // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMechanic)
	FRotator deltaRotation;                                        // 0x3f4

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatMechanic)
	float actionTime;                                              // 0x400

	virtual void BeginPlay() override;                             // 0x10CE50
	virtual void Tick(float DeltaSeconds) override;                // 0x133DF0
	virtual void OnSwitch(int32 InState) override;                 // 0x123430
	virtual void SetupSpecialCollision() override;                 // 0x127D20
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127400
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x127870
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124360

	void SetOpened();                                              // FUN_140128830
	void SetClosed();                                              // FUN_140113FC0

	int32 State;                                                   // 0x404: 0 opening, 1 closing, 2 closed, 3 open
	FVector ClosedLocation;                                        // 0x408
	FRotator ClosedRotation;                                       // 0x414
	float Alpha;                                                   // 0x420
	bool PlacementClosed[2];                                       // 0x424
};

// Code keypad: ten buttons; a full code is checked against the linked door's key codes
UCLASS()
class AFlatNumbers : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number1;   // 0x3e8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number2;   // 0x3f0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number3;   // 0x3f8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number4;   // 0x400
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number5;   // 0x408
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number6;   // 0x410
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number7;   // 0x418
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number8;   // 0x420
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number9;   // 0x428
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers) UStaticMeshComponent* Number10;  // 0x430

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers)
	AFlatDoor* LinkDoor;                                           // 0x438

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers)
	UMaterialInterface* LightMaterial;                             // 0x440

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatNumbers)
	UMaterialInterface* TempDefaultMaterial;                       // 0x448

	virtual void BeginPlay() override;                             // 0x10CF50
	virtual void Tick(float DeltaSeconds) override;                // 0x1341A0
	virtual void OnObjectTypeSet() override;                       // 0x123A30

	UStaticMeshComponent* GetNumber(int32 Index) const;            // FUN_14011A510
	void CheckCode();                                              // FUN_14010ACE0
	// Which button a component is, or -1 (FUN_14011A590)
	int32 GetButtonIndex(UPrimitiveComponent* Component) const;
	// Presses a button that is up, while at most three are down (FUN_140113E10)
	void PressButton(int32 Index);

	int32 ButtonState[10];                                         // 0x450: 0 pressing, 1 lit, 2 releasing, 3 up
	float ButtonTimer[10];                                         // 0x478
	FString Entered;                                               // 0x4a0
	float CheckTimer;                                              // 0x4b0
	bool bOpened;                                                  // 0x4b4
};

// Radio: while switched on it plays and is a Danger noise every second
UCLASS()
class AFlatRadio : public AFlatInteractive
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatRadio)
	UAudioComponent* AudioComponent;                               // 0x3f0

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatRadio)
	USoundCue* RadioSound;                                         // 0x3f8

	virtual void BeginPlay() override;                             // 0x10D430
	virtual void Tick(float DeltaSeconds) override;                // 0x134FF0
	virtual void OnActiveChanged(bool bNewActive) override;        // 0x1262C0

	float NoiseTimer;                                              // 0x400
};

// Light switch / power switch: switches the linked objects (bulbs, bulb holders, mechanics)
UCLASS()
class AFlatSwitcher : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatSwitcher)
	TArray<AFlatObject*> linkEmbodys;                              // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatSwitcher)
	bool bSwitchOn;                                                // 0x3f8

	UFUNCTION(BlueprintCallable, Category = FlatSwitcher)
	void SetSwitchOn(bool switchOn);

	virtual void BeginPlay() override;                             // 0x10D490
	virtual void SetupSpecialCollision() override;                 // FUN_140127E30
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x1274E0
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1279A0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124410

	bool PlacementOn[2];                                           // 0x3f9
};

UCLASS()
class AFlatTV : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTV)
	UMaterial* materialOff;                                        // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTV)
	UMaterial* materialOn;                                         // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTV)
	bool bSwitchOn;                                                // 0x3f8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTV)
	USoundCue* Sound;                                              // 0x400

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTV)
	UAudioComponent* AudioComponent;                               // 0x408

	virtual void Tick(float DeltaSeconds) override;                // 0x135900
	virtual void OnObjectTypeSet() override;                       // FUN_140123F10
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127510
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1279B0
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124440

	// bBySosed: the Neighbor switched it, its noise does not alert him (FUN_140131180)
	void SetSwitchOn(bool bOn, bool bBySosed);

	bool PlacementOn[2];                                           // 0x410
	float NoiseTimer;                                              // 0x414
	bool bNoAlert;                                                 // 0x418
};

// Tomato: thrown by the Neighbor; splats on walls and floors and leaves trash
UCLASS()
class AFlatTomato : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatTomato)
	UParticleSystem* collisionParticles;                           // 0x3e8

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatTomato)
	UStaticMesh* TrashMesh;                                        // 0x3f0

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = FlatTomato)
	UStaticMesh* TmpFreshMesh;                                     // 0x3f8

	virtual void BeginPlay() override;                             // 0x10D4C0
	virtual void OnObjectTypeSet() override;                       // 0x123F70
	virtual void OnHitActor(AActor* Other, const FVector& NormalImpulse, const FHitResult& Hit) override;      // 0x125360
	virtual void OnHitHuman(AHuman* Human, const FVector& NormalImpulse, const FHitResult& Hit) override;      // 0x125C60
	virtual void OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit) override; // 0x125480
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x123900
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x1279D0

	bool bTrash;                                                   // 0x400
};

// Bucket placed on a door: falls on whoever opens it
UCLASS()
class AFlatTrapBucket : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTrapBucket)
	UTrapComponent* TrapComponent;                                 // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTrapBucket)
	AFlatDoor* linkDoor;                                           // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTrapBucket)
	int32 linkDoorPartIndex;                                       // 0x3f8

	virtual void RemoveObject() override;                          // 0x116890
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x127540
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x127A00
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x124470

	// Puts the bucket on top of the door, over wing Part (FUN_14010B180)
	void AttachToDoor(AFlatDoor* Door, int32 Part);
	// The door was opened: the bucket falls and blurs the player's view for 3 seconds (FUN_14010C550)
	void FallOn(AHuman* Human);

	AFlatDoor* PlacementDoor[2];                                   // 0x400
	int32 PlacementPart[2];                                        // 0x410
};

UCLASS()
class AFlatTrapChair : public AFlatChair
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatTrapChair)
	UTrapComponent* TrapComponent;                                 // 0x400
};

UCLASS()
class AFlatUltraviolet : public AFlatInteractive
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatUltraviolet)
	UPointLightComponent* PointLightComponent;                     // 0x3f0

	virtual void BeginPlay() override;                             // FUN_14010CDA0
	virtual void Tick(float DeltaSeconds) override;                // FUN_140133CE0
	virtual void OnModeChanged(EFlatObjectMode::Type NewMode) override;   // 0x1239C0
	virtual void OnActiveChanged(bool bNewActive) override;        // 0x126300
	void UpdateLight();                                            // FUN_140147A00

	AHuman* Human;                                                 // 0x3f8
	TEnumAsByte<EFlatObjectMode::Type> CachedMode;                 // 0x400
};

// Window: can be boarded and crashed by thrown objects; broken glass comes back the next day
UCLASS()
class AFlatWindow : public AFlatStaticMesh
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	USoundCue* crashSound;                                         // 0x3e8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	FVector windowCenterPoint;                                     // 0x3f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	UStaticMeshComponent* boardedMeshComponent;                    // 0x400

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	UStaticMeshComponent* glassMeshComponent;                      // 0x408

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	bool bBoarded;                                                 // 0x410

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	bool bCrashed;                                                 // 0x411

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FlatWindow)
	UClass* windowDebrisClass;                                     // 0x418

	virtual void BeginPlay() override;                             // 0x10D4F0
	virtual void OnObjectTypeSet() override;                       // 0x124030
	virtual void OnHitFlatObject(AFlatObject* Other, const FVector& NormalImpulse, const FHitResult& Hit) override; // 0x125D80
	virtual void StoreSpecificPlacement(int32 Slot) override;      // 0x1275A0
	virtual void RestoreSpecificPlacement(int32 Slot, bool bInstant) override; // 0x127B10
	virtual int8 GetSpecificPlacementState(int32 Slot) const override;  // 0x1244A0

	void SetBoarded(bool bBoard);                                  // FUN_14012FB20
	void SetCrashed(bool bCrash);                                  // FUN_14012FB90
	// Broken by the dream giant: as a hit by a thrown object, the shards pushed along ImpulseDirection (FUN_1401145A0)
	void Crash(const FVector& ImpulseDirection);

	bool bSilentCrash;                                             // 0x420
	int32 RepairCounter;                                           // 0x424
	bool PlacementCrashed[2];                                      // 0x428
	bool PlacementBoarded[2];                                      // 0x42a
};
