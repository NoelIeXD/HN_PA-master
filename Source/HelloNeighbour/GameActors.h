// Level helpers: ambience volumes, the event log, markers, the music, the trap placer, the ultraviolet decal, window
// debris and the mouse gestures. Comments give the member offsets of the original Win64 build.

#pragma once

#include "HNTypes.h"
#include "PhysicsEngine/DestructibleActor.h"
#include "GameActors.generated.h"

class AHuman;
class ASosed;
class AFlatObject;
class AFlatDoor;
class AFlatWindow;
class AFlatCupboard;
class AFlatBed;
class AFlatMantrap;
class AFlatCamera;
class AModeGameplay;
class AImportantPoint;

// Tells the music when the player enters or leaves a house (tags human_house / sosed_house)
UCLASS()
class AAmbienceVolume : public AVolume
{
	GENERATED_UCLASS_BODY()

	UFUNCTION(BlueprintCallable, Category = AmbienceVolume)
	void SignOnBeginOverlap(AActor* OtherActor);

	UFUNCTION(BlueprintCallable, Category = AmbienceVolume)
	void SignOnEndOverlap(AActor* OtherActor);
};

// One entry of the event log (0x14 bytes)
struct FHNEvent
{
	enum Type
	{
		Take = 0,
		Drop = 2,
		Caught = 5,
		Mantrap = 6,
	};

	FVector Location;                                              // 0x0
	int32 EventType;                                               // 0xc
	float Time;                                                    // 0x10
};

// Log of what the player did and where
UCLASS()
class AEventMgr : public AActor
{
	GENERATED_UCLASS_BODY()

	virtual void BeginDestroy() override;                          // 0x10C650
	virtual void Tick(float DeltaSeconds) override;                // 0x133140

	void AddTakeEvent(const FVector& Location);                    // FUN_14014A880
	void AddDropEvent(const FVector& Location);                    // FUN_14014A770
	void AddCaughtEvent(const FVector& Location);                  // FUN_14014A660
	void AddMantrapEvent(const FVector& Location);                 // FUN_14014A990
	void AddEvent(int32 EventType, const FVector& Location);

	TArray<FHNEvent*> Events;                                      // 0x2f0
};

// Billboard placeholder for furniture
UCLASS()
class AFakeFurniture : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = FakeFurniture)
	UBillboardComponent* billboardComponent;                       // 0x2f0

	virtual void Tick(float DeltaSeconds) override;                // 0x133140
};

// One mouse gesture event (0x14 bytes): 0 down, 1 up, 2 move, 3 click
struct FGestEvent
{
	FVector2D Position;                                            // 0x0
	FVector2D Delta;                                               // 0x8
	uint8 Type;                                                    // 0x10
};

// State of one mouse button (0x30 bytes)
struct FGestButton
{
	bool bDown;                                                    // 0x0
	FVector2D StartPosition;                                       // 0x4
	FGestEvent* Events[4];                                         // 0x10: down, up, move, click of this frame
};

// Mouse gestures of the left and right button
UCLASS()
class AGestMgr : public AActor
{
	GENERATED_UCLASS_BODY()

	virtual void Tick(float DeltaSeconds) override;                // FUN_140135E20
	void ClearEvents();                                            // FUN_140117750

	FGestButton Buttons[2];                                        // 0x2f0
};

// A place the trap placer may guard (tag barricade: where barricades are piled up)
UCLASS()
class AImportantPoint : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = ImportantPoint)
	UBillboardComponent* billboardComponent;                       // 0x2f0

	virtual void Tick(float DeltaSeconds) override;                // 0x133140
};

// Room marker (tags kitchen, hall, lobby, tvroom...)
UCLASS()
class AMarker : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Marker)
	UBillboardComponent* billboardComponent;                       // 0x2f0

	virtual void Tick(float DeltaSeconds) override;                // 0x133140
};

// The music: the Neighbor's mode, the place of the player and the time of day pick the track; tracks fade
UCLASS()
class AMusic : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	UAudioComponent* AudioComponent;                               // 0x2f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Day;                                                // 0x2f8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Night;                                              // 0x300

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Morning;                                            // 0x308

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Evening;                                            // 0x310

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* House;                                              // 0x318

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Attack;                                             // 0x320

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Hunt;                                               // 0x328

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Idle;                                               // 0x330

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Music)
	USoundCue* Catch;                                              // 0x338

	UFUNCTION(BlueprintCallable, Category = Music)
	void SignOnAudioFinished();

	virtual void BeginPlay() override;                             // 0x10DA90
	virtual void Tick(float DeltaSeconds) override;                // 0x138840

	// Fades the current track out and Sound in, or switches at once (FUN_140149D90)
	void FadeTo(USoundCue* Sound, bool bInstant);
	void OnEnterVolume(AActor* Volume);                            // FUN_140123470
	void OnLeaveVolume(AActor* Volume);                            // FUN_140123500
	void OnCaught();                                               // FUN_140123760
	// The dream music, or silence (FUN_140131210)
	void PlayDream(USoundCue* Sound);

	int32 Place;                                                   // 0x340: 0 outside, 1 player's house, 2 Neighbor's house
	int32 Playing;                                                 // 0x344: 1 attack, 2 idle, 3 hunt, 4 house, 5..8 time of day, 10 caught
	int32 Fade;                                                    // 0x348: 0 in, 1 out, 2 none
	ASosed* Sosed;                                                 // 0x350
	AHuman* Human;                                                 // 0x358
	int32 LastLighting;                                            // 0x360
	AModeGameplay* Mode;                                           // 0x368
	USoundCue* Pending;                                            // 0x370
};

// Spawn point for objects of targetCalss placed at a random one of these
UCLASS()
class ARandPlace : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = RandPlace)
	UClass* targetCalss;                                           // 0x2f0 (sic)

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = RandPlace)
	UBillboardComponent* billboardComponent;                       // 0x2f8
};

UCLASS()
class ASosedActionsVolume : public AVolume
{
	GENERATED_UCLASS_BODY()
};

// A spot the trap placer watches (0x58 bytes): a door, a window, a hiding place, a point, a barricade spot, or a place
// where the player's path crosses itself
struct FTrapperEntry
{
	AFlatDoor* Door;                                               // 0x00
	AFlatWindow* Window;                                           // 0x08
	AFlatCupboard* Cupboard;                                       // 0x10
	AFlatBed* Bed;                                                 // 0x18
	AImportantPoint* Point;                                        // 0x20
	AImportantPoint* Barricade;                                    // 0x28
	FVector Location;                                              // 0x30
	float Probability;                                             // 0x3c: weight relative to the highest
	float TimeSinceVisit;                                          // 0x40
	bool bFlag;                                                    // 0x44
	int32 VisitCount;                                              // 0x48
	bool bInside;                                                  // 0x4c
	AFlatObject* Trap;                                             // 0x50

	FTrapperEntry()
		: Door(nullptr), Window(nullptr), Cupboard(nullptr), Bed(nullptr), Point(nullptr), Barricade(nullptr)
		, Location(FVector::ZeroVector), Probability(0.f), TimeSinceVisit(3600.f), bFlag(false), VisitCount(0), bInside(false)
		, Trap(nullptr)
	{}
};

// A place where the player's path crosses itself, with how often (0x10 bytes)
struct FPathCrossing
{
	FVector Location;
	int32 Count;
};

// Crossings within 200 units of the first one (0x20 bytes)
struct FCrossingCluster
{
	TArray<FVector> Members;
	FVector Center;
	int32 Count;
};

// Watches where the player goes and, at the start of a day, sets traps there: buckets and chairs at doors, boards and
// mantraps at windows, mantraps and cameras where his path crosses itself, barricades at barricade points
UCLASS()
class ATrapper : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	UClass* tomatoClass;                                           // 0x2f0

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	UClass* mantrapClass;                                          // 0x2f8

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	UClass* cameraClass;                                           // 0x300

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	UClass* doorBucketClass;                                       // 0x308

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	UClass* chairClass;                                            // 0x310

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = Trapper)
	TArray<UClass*> barricadeClasses;                              // 0x318

	virtual void BeginPlay() override;                             // FUN_14010DB60
	virtual void Tick(float DeltaSeconds) override;                // FUN_14013A3A0

	// Is the location inside the bounds of the Neighbor's house (the nav mesh volume tagged sosed_actions) (0x1119B0)
	bool IsInsideHouseArea(const FVector& Location);
	// Moves the object to a random ARandPlace for its class; false if there is none (FUN_14012E610)
	bool PlaceAtRandPlace(AFlatObject* Object);
	void PlaceTraps();                                             // FUN_14010F510
	void UpdateEntries();                                          // FUN_140147BA0
	void FindCrossings(TArray<FPathCrossing>& OutCrossings);       // FUN_14010ECF0
	void ClusterCrossings(const TArray<FPathCrossing>& Points, TArray<FCrossingCluster>& Clusters); // FUN_14010F160
	// 2D intersection of the segments P1-P2 and Q1-Q2; Z of the result is the lowest of the four (FUN_1401204C0)
	bool SegmentsIntersect(const FVector& P1, const FVector& P2, const FVector& Q1, const FVector& Q2, FVector& Out);
	AFlatMantrap* SpawnMantrap(const FVector& Location);           // FUN_140122590
	AFlatCamera* SpawnCamera(const FVector& Location);             // FUN_140121E40
	bool SpawnBarricades(const FVector& Location);                 // FUN_1401211C0

	bool bDebug;                                                   // 0x328
	AHuman* Human;                                                 // 0x330
	AActor* HouseArea;                                             // 0x338
	TArray<FVector> HumanPath;                                     // 0x340
	float PathTimer;                                               // 0x350
	TArray<FTrapperEntry> Entries;                                 // 0x358
	float MaxWeight;                                               // 0x368
	TArray<FPathCrossing> Crossings;                               // 0x370
};

// Decal whose material shows where the player's ultraviolet light shines
UCLASS()
class AUltravioletDecal : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = UltravioletDecal)
	UDecalComponent* DecalComponent;                               // 0x2f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = UltravioletDecal)
	UBillboardComponent* SpriteComponent;                          // 0x2f8

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = UltravioletDecal)
	UArrowComponent* ArrowComponent;                               // 0x300

	virtual void BeginPlay() override;                             // FUN_14010DEF0
	virtual void Tick(float DeltaSeconds) override;                // FUN_14013AE00

	AHuman* Human;                                                 // 0x308
	UMaterialInstanceDynamic* Material;                            // 0x310
};

// Shards of a broken window, removed after 1.5 seconds
UCLASS()
class AWindowDebris : public ADestructibleActor
{
	GENERATED_UCLASS_BODY()

	virtual void BeginPlay() override;                             // FUN_14010DF30
	virtual void Tick(float DeltaSeconds) override;                // FUN_14013AF70

	float LifeTime;                                                // 0x310
};
