// The Neighbor ("sosed" is Russian for neighbor), his AI controller and the Blueprint scripting helper
// ASosedController. His brain is the tree of FBehavior objects in Behaviors.h. Comments give the member offsets of the
// original Win64 build.

#pragma once

#include "HNTypes.h"
#include "Characters.h"
#include "Sosed.generated.h"

class FBehavior;
class AFlatObject;
class AFlatDoor;
class AFlatMantrap;

// A door he is passing through; it is closed behind him once he is 70 units past it (0x20 bytes)
struct FSosedDoor
{
	AFlatDoor* Door;                                               // 0x00
	bool bFront;                                                   // 0x08: on which side he was when he reached it
	FVector LastLocation;                                          // 0x0c: where he was while still on that side
	bool bPassed;                                                  // 0x18
};

UCLASS()
class ASosed : public ACharacterEx
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) USoundCue* stepSound;                       // 0x510
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float slowSpeed;                            // 0x518
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float warningSpeed;                         // 0x51c
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float runSpeed;                             // 0x520
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float viewDistance;                         // 0x524
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float viewAngleWidth;                       // 0x528
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) float viewAngleHeight;                      // 0x52c
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UClass* standartBlueprint;                  // 0x530
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationWindow;           // 0x538
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationWindow2;          // 0x540
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCleaning;         // 0x548
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCooking;          // 0x550
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationSitdown;          // 0x558
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBedStart;         // 0x560
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBedEnd;           // 0x568
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorFrontLeft;    // 0x570
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorBackLeft;     // 0x578
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorFrontRight;   // 0x580
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorBackRight;    // 0x588
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorFrontDouble;  // 0x590
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDoorBackDouble;   // 0x598
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTraining1;        // 0x5a0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTraining2;        // 0x5a8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTVStart;          // 0x5b0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTVSit;            // 0x5b8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationStandup;          // 0x5c0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTVRandom1;        // 0x5c8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTVRandom2;        // 0x5d0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationTVRandom3;        // 0x5d8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationMantrap;          // 0x5e0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationJumpStart;        // 0x5e8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationJumpLoop;         // 0x5f0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationJumpEnd;          // 0x5f8
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationChoke;            // 0x600
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBedLookStart;     // 0x608
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBedLookTake;      // 0x610
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBedLook;          // 0x618
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationPourFlower;       // 0x620
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBathIn;           // 0x628
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBathOut;          // 0x630
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBathWash;         // 0x638
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationBathOpen;         // 0x640
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCleanFloorStart;  // 0x648
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCleanFloorAction; // 0x650
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCleanFloorMove;   // 0x658
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationWashHands;        // 0x660
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDreamLookStart;   // 0x668
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDreamLook;        // 0x670
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDreamSearch;      // 0x678
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationDreamGrab;        // 0x680
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCarStart;         // 0x688
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCarEnd;           // 0x690
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) UAnimationAsset* animationCarLoop;          // 0x698
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) bool bDebugBehaviors;                       // 0x6a0
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) bool bDebugHead;                            // 0x6a1
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) bool bDebugPath;                            // 0x6a2
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Sosed) USoundCue* DreamSound;                      // 0x6a8

	// The Neighbor (the last one found) (0x118E40)
	UFUNCTION(BlueprintCallable, Category = Sosed)
	static ASosed* FindSosed();

	UFUNCTION(BlueprintCallable, Category = Sosed)
	AHuman* GetHuman();

	UFUNCTION(BlueprintCallable, Category = Sosed)
	TEnumAsByte<ESosedMode::Type> GetMode();

	// Where the head looks, for the animation Blueprint (0x11B0F0)
	UFUNCTION(BlueprintCallable, Category = Sosed)
	FVector HeadGetTarget();

	UFUNCTION(BlueprintCallable, Category = Sosed)
	bool IsLookaround();

	// "apply_key", "apply_tool" and the other actions of the level are passed to the behaviors (0x124710)
	UFUNCTION(BlueprintCallable, Category = Sosed)
	void OnGameAction(FString action);

	// ---- not reflected ----------------------------------------------------------------------------------------------
	virtual void BeginDestroy() override;                          // 0x10C850
	virtual void BeginPlay() override;                             // 0x10DB00
	virtual void Tick(float DeltaSeconds) override;                // 0x139570
	virtual void PlayStepSound(USoundCue* Sound) override;         // 0x128020

	// Remembers a door that is opening or open when he passes it (0x10B680)
	void RememberDoor(AFlatDoor* Door);
	// Can he see the object (0x112DC0); bFullCone ignores the view cone
	bool CanSeeObject(AFlatObject* Object, bool bFullCone);
	// How visible the player is to him (0x113D30)
	float GetHumanVisibility(AHuman* Target, bool bFullCone);
	// The actor location raised by the capsule half height (0x11AFF0)
	FVector GetHeadLocation() const;
	// The direction the head looks: the look-around rotation while looking around, else the body (0x6dc/0x6f4)
	const FRotator& GetLookRotation() const { return LookAroundState < 1 ? HeadRotation : LookRotation; }
	void StartAttack();                                            // 0x122F50
	void StartHunt();                                              // 0x122FD0
	void StartIdle();                                              // 0x123050
	// The behavior of the round: Round0 before he met the player, Round1/Round2 by the day, idle after the tool, the
	// dream in phase 8 (0x1230D0)
	void StartRoundScript();
	// Back to the start marker with nothing in his hands (ASosed::Restart, 0x12E060)
	void RestartScript();
	void PushSpeed(float Speed);                                   // 0x12D370
	void PopSpeed();                                               // 0x12BA50
	void SetRoot(FBehavior* NewRoot);                              // 0x12FAD0
	// He stepped into a mantrap (0x12FD10)
	void OnMantrap(AFlatMantrap* Mantrap);
	// Back to the animation Blueprint (0x132080)
	void ResetAnimation();
	// Turns him to Yaw at once (0x1312C0)
	void SetTargetYaw(float Yaw);
	// Holds an object at the left/right hand socket of its flat component (0x132540 / 0x132600)
	void TakeLeft(AFlatObject* Object);
	void TakeRight(AFlatObject* Object);
	// Lets go of the object (any object when null) (0x1177D0 / 0x117820)
	void DropLeft(AFlatObject* Object);
	void DropRight(AFlatObject* Object);
	// View cone of the head (0x11AEC0)
	void DrawHeadDebug(const FRotator& Rotation, float LifeTime);
	// Deletes the behavior tree (the original's "if (Root) delete Root; Root = nullptr;")
	void DestroyRoot();

	bool bIntroDone;                                               // 0x6b0: the first round is over
	bool bKeyApplied;                                              // 0x6b1
	bool bToolApplied;                                             // 0x6b2
	AHuman* Human;                                                 // 0x6b8
	FBehavior* Root;                                               // 0x6c0
	FBehavior* QueuedRoot;                                         // 0x6c8: replaces Root when it can be interrupted
	int32 DetectionState;                                          // 0x6d0: 0 unaware, 1 noticing, 2 sees the player
	float DetectionTime;                                           // 0x6d4
	int32 LookAroundState;                                         // 0x6d8: > 0 while looking around
	FRotator HeadRotation;                                         // 0x6dc
	FRotator LastHeadRotation;                                     // 0x6e8
	FRotator LookRotation;                                         // 0x6f4
	bool bWatchObjects;                                            // 0x700
	AFlatObject* RightHandObject;                                  // 0x708
	AFlatObject* LeftHandObject;                                   // 0x710
	float TargetYaw;                                               // 0x718
	TEnumAsByte<ESosedMode::Type> Mode;                            // 0x71c
	TArray<float> SpeedStack;                                      // 0x720
	TArray<FSosedDoor> RememberedDoors;                            // 0x730
	bool bAggressive;                                              // 0x740: attacking or hunting
	float Suspicion;                                               // 0x744
	bool bDoorWatch;                                               // 0x748
	int32 Round;                                                   // 0x74c

	// ---- not in the original ----
	// Counts the replacements of Root: a behavior whose update replaced the whole tree (deleting itself) sees it change
	// and returns at once (see FBehavior::UpdateChild)
	int32 RootSerial;
	// Set while the Neighbor is destroyed: the behaviors' destructors then leave the animation, speed and music alone
	bool bTearingDown;
	// A separate Neighbor that an ASosedController with bOwnNeighbor drives: no rounds, no attacking, no door memory, and
	// FindSosed (the game's Neighbor) skips it. Set before he is spawned.
	bool bScriptPuppet;
};

// The AI controller of the Neighbor, with his own path following component
UCLASS()
class ASosedAIController : public AAIController
{
	GENERATED_UCLASS_BODY()
};

// Scripting helper used by Blueprints: commands the Neighbor and reports when an action ends
UCLASS()
class ASosedController : public AActor
{
	GENERATED_UCLASS_BODY()

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void MoveToLocation(const FVector& location);

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void MoveToObject(AFlatObject* pObject);

	UFUNCTION(BlueprintImplementableEvent, Category = SosedController)
	void OnActionFinish();

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void PlayAnim(UAnimationAsset* animation, bool autoDefault);

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void PopSpeed();

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void PushSpeed(float speed);

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void SetSosedLocation(const FVector& location);

	UFUNCTION(BlueprintCallable, Category = SosedController)
	void SetSosedRotation(float rotationYaw);

	// Not in the original: spawns and drives a Neighbor of its own, at this actor's place, instead of taking over the
	// game's Neighbor (who goes on as usual)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = SosedController)
	bool bOwnNeighbor;

	// Not in the original: the Neighbor looks around for the given seconds (his own look-around behavior)
	UFUNCTION(BlueprintCallable, Category = SosedController)
	void LookAround(float duration);

	virtual void BeginPlay() override;                             // 0x10DB40
	virtual void Tick(float DeltaSeconds) override;                // 0x13A2B0
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override; // not in the original: removes its own Neighbor

	ASosed* Sosed;                                                 // 0x2f0
};
