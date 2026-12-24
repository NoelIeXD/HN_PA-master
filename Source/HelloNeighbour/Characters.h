// Characters: ACharacterEx (shared by the player and the Neighbor), the player AHuman and his controller.
// Comments give the member offsets of the original Win64 build.

#pragma once

#include "HNTypes.h"
#include "FlatComponents.h"
#include "Characters.generated.h"

class AFlatObject;
class AFlatMantrap;
class AFlatBed;
class AFlatCupboard;
class AFlatDoor;
class AFlatKey;
class ASosed;
class AGameplayHUD;
class AHumanController;

// Base of the player and the Neighbor: movement tracking for the animation Blueprints, footstep sounds every stepLength
// and the eye height transition of crouching
UCLASS()
class ACharacterEx : public ACharacter
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = CharacterEx)
	float stepLength;                                              // 0x4b0

	// +/- the walk speed while moving (sign: against the actor's facing), 0 when standing (0x11AB00)
	UFUNCTION(BlueprintCallable, Category = CharacterEx)
	float GetSpeed();

	UFUNCTION(BlueprintCallable, Category = CharacterEx)
	bool IsJumped();

	UFUNCTION(BlueprintCallable, Category = CharacterEx)
	bool IsMoving();

	// ---- not reflected ----------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;                             // 0x10C8A0
	virtual void Tick(float DeltaSeconds) override;                // 0x132B00
	virtual void SetupPlayerInputComponent(UInputComponent* InInputComponent) override; // 0x131C70
	virtual void Landed(const FHitResult& Hit) override;           // 0x1204A0
	virtual void PlayStepSound(USoundCue* Sound) {}                // slot 234

	FVector LastStepLocation;                                      // 0x4b4
	bool bJumped;                                                  // 0x4c0
	FVector SpawnLocation;                                         // 0x4c8
	float StepDistance;                                            // 0x4d4
	FVector LastLocation;                                          // 0x4e4
	FVector LastDelta;                                             // 0x4f0: location of the previous tick minus the current one
	int32 StillFrames;                                             // 0x4fc
	int32 CrouchState;                                             // 0x500: 0 standing, 1 standing up, 2 crouched, 3 crouching
	float StandHalfHeight;                                         // 0x504
	float StandEyeHeight;                                          // 0x508
	float CrouchEyeHeight;                                         // 0x50c
};

// The player
UCLASS()
class AHuman : public ACharacterEx
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	USoundCue* stepSound;                                          // 0x510

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	float activeDistance;                                          // 0x518: reach of the use/take traces

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	float passiveDistance;                                         // 0x51c: distance of a held object

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	ULeftHandleComponent* leftHandleComponent;                     // 0x520

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	URightHandleComponent* rightHandleComponent;                   // 0x528

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	UInventoryComponent* inventoryComponent;                       // 0x530

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	UMaterialInstanceDynamic* postProcessMaterial;                 // 0x538

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	UMaterial* postProcessMaterialSrc;                             // 0x540

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	USpotLightComponent* FlashlightComponent;                      // 0x548

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	UPointLightComponent* UltravioletComponent;                    // 0x550

	// Not in the original game: holding L2 on large furniture (nightstand, cupboard, fridge, table, sofa, bed) drags it
	// with the right hand's dragging code, which the pre-alpha has but never starts. Off by default, as in the original.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Human)
	bool bCanDragFurniture;

	// ---- not reflected ----------------------------------------------------------------------------------------------
	virtual void BeginPlay() override;                             // 0x10D680
	virtual void Tick(float DeltaSeconds) override;                // 0x1360F0
	virtual void SetupPlayerInputComponent(UInputComponent* InInputComponent) override; // 0x131300
	virtual void PlayStepSound(USoundCue* Sound) override;         // 0x127F20

	// Square: use what is in front of the camera (0x11F250)
	void Use();
	void CrouchDown();                                             // 0x116600 (not ACharacter::Crouch)
	void StandUp();                                                // 0x147440 (not ACharacter::UnCrouch)
	void ToggleCrouch();                                           // 0x11F1F0
	// The Neighbor caught the player (0x116680)
	void Caught();
	// Is the location on screen and not blocked (0x112270)
	bool CanSeeLocation(const FVector& Location);
	// Back at the start for the next day (FUN_14012DAA0)
	void ResetForNextPhase();
	// Caught in a mantrap (FUN_14012FC10)
	void OnMantrap(AFlatMantrap* Mantrap);
	// Walk speed stack: the top value is the CharacterMovement's MaxWalkSpeed (FUN_14012D2D0 / FUN_14012B9E0)
	void PushSpeed(float Speed);
	void PopSpeed(float Speed);
	// Trace for using and taking: with the FlatObject channel a FlatObjectReserve hit counts when nothing on the
	// FlatObject channel is in front of it; otherwise the first non-static object or else the first hit (FUN_140146DE0)
	bool TraceUse(FHitResult& OutHit, const FVector& Start, const FVector& End, ECollisionChannel Channel);
	bool HideInCupboard(AFlatCupboard* Cupboard);                  // FUN_1401466C0
	bool HideUnderBed(AFlatBed* Bed);                              // FUN_1401474C0
	// Not in the original (bCanDragFurniture): starts dragging large furniture, and lets go of it before jumping,
	// crouching or using something (which would lift or sink it with the player)
	void StartDrag(AFlatObject* Object);
	void LetGoDraggedObject();

	// input handlers (bound in SetupPlayerInputComponent)
	void InputTurnX(float Value);                                  // FUN_14011FF00
	void InputTurnY(float Value);                                  // FUN_14011FF90
	void InputMoveAxisX(float Value);                              // FUN_14011E4B0
	void InputMoveAxisY(float Value);                              // FUN_14011E540
	void InputJump();                                              // FUN_14011D960
	void InputMoveFrontPressed();                                  // 0x11FE30
	void InputMoveFrontReleased();                                 // 0x11D8E0
	void InputMoveBackPressed();                                   // 0x11FDE0
	void InputMoveBackReleased();                                  // 0x11D8C0
	void InputMoveRightPressed();                                  // 0x11FEA0
	void InputMoveRightReleased();                                 // 0x11D920
	void InputMoveLeftPressed();                                   // 0x11FE50
	void InputMoveLeftReleased();                                  // 0x11D900
	void InputL1Pressed();                                         // 0x11DC00
	void InputL1Released();                                        // 0x11DB80
	void InputL2Pressed();                                         // FUN_14011DC80: take an object in the left hand
	void InputL2Released();                                        // FUN_14011DC20: let go of a dragged object
	void InputCrossUp();                                           // FUN_14011D830
	void InputCrossDown();                                         // FUN_14011D6B0
	void InputCrossRight();                                        // FUN_14011D7B0
	void InputCrossLeft();                                         // FUN_14011D730
	void InputR2Pressed();                                         // 0x11F1E0
	void InputR2Released();                                        // FUN_14011F030
	void InputR1Pressed();                                         // FUN_14011E5B0: switch / throw / apply
	void InputR1Released();                                        // 0x11E5A0
	void InputL3Pressed();                                         // 0x11FDD0
	void InputL3Released();                                        // 0x11D8B0
	void InputPeekLeft();                                          // FUN_140120F70 (C)
	void InputPeekRight();                                         // FUN_140120D20 (Z)
	void InputPeekReleased();                                      // FUN_14011D940

	ASosed* Sosed;                                                 // 0x558: the Neighbor (looked at when caught, ignored by CanSeeLocation)
	AHumanController* HumanController;                             // 0x560
	AGameplayHUD* HUD;                                             // 0x568
	APostProcessVolume* PostVolume;                                // 0x570: the volume tagged post_volume, carried along
	FRotator StartRotation;                                        // 0x578
	float StartEyeHeight;                                          // 0x584
	bool bShowKeyNames;                                            // 0x588: debug
	bool bCanSleep;                                                // 0x589
	FVector MoveDirectionA;                                        // 0x590: front/back keys, or the stick's X axis
	float MoveScaleA;                                              // 0x59c
	FVector MoveDirectionB;                                        // 0x5a0: left/right keys, or the stick's Y axis
	float MoveScaleB;                                              // 0x5ac
	FVector MoveDirection;                                         // 0x5b0
	int8 MoveForward;                                              // 0x5bc: 1 front, -1 back
	int8 MoveRight;                                                // 0x5bd: 1 right, -1 left
	bool bSprintKey;                                               // 0x5be
	bool bSprinting;                                               // 0x5bf
	float SprintEyeHeight;                                         // 0x5c0
	float SprintPhase;                                             // 0x5c4
	TArray<float> SpeedStack;                                      // 0x5c8
	bool bL1Held;                                                  // 0x5d8
	float L1HoldTime;                                              // 0x5dc
	bool bR1Held;                                                  // 0x5e0
	bool bR2Held;                                                  // 0x5e1
	bool bR2Tap;                                                   // 0x5e2
	int32 InventorySlot;                                           // 0x5e4
	int32 CaughtState;                                             // 0x5e8: 1 turning to the Neighbor, 2 fading out, 3 done
	FRotator CaughtRotation;                                       // 0x5ec
	float CaughtTimer;                                             // 0x5f8
	APostProcessVolume* BlendVolume;                               // 0x600: the volume the post process material is added to
	AFlatMantrap* MantrapCaught;                                   // 0x608
	TArray<float> JumpPressTimes;                                  // 0x610
	int32 ScreenFxState;                                           // 0x620: 0 bucket, 1 tomato, 2 none
	bool bScreenFxSettled;                                         // 0x624
	float ScreenFxTime;                                            // 0x628
	float ScreenFxParams[4];                                       // 0x62c: target ColorGamma (3) and DepthOfFieldScale
	int32 ShakeState;                                              // 0x63c
	float ShakePhase;                                              // 0x640
	float ShakeAmplitude;                                          // 0x644
	FRotator ShakeRotation;                                        // 0x648
	int32 BedHideState;                                            // 0x658: 1 eye down, 2 crawling under, 3 hidden, 4 out, 5 eye up
	AFlatBed* HideBed;                                             // 0x660
	FVector BedStart;                                              // 0x668
	FVector BedTarget;                                             // 0x674
	float BedEyeTarget;                                            // 0x680
	float BedEyeStart;                                             // 0x684
	float BedTimer;                                                // 0x688
	int32 CupboardHideState;                                       // 0x690: 1 stepping in, 2 inside
	float CupboardTimer;                                           // 0x694
	AFlatCupboard* HideCupboard;                                   // 0x698
	FVector CupboardStart;                                         // 0x6a0
	FVector CupboardTarget;                                        // 0x6ac
	int32 KeyActionState;                                          // 0x6b8
	float KeyActionTimer;                                          // 0x6bc
	float KeyActionTime;                                           // 0x6c0
	AFlatKey* KeyActionKey;                                        // 0x6c8
	AFlatDoor* KeyActionDoor;                                      // 0x6d0
	FVector KeyActionLocation;                                     // 0x6d8
	int32 PeekState;                                               // 0x6e8: 1/3 leaning out, 2/4 leaning, 5 back
	FVector PeekStart;                                             // 0x6ec
	FVector PeekTarget;                                            // 0x6f8
	FRotator PeekStartRotation;                                    // 0x704
	FRotator PeekTargetRotation;                                   // 0x710
	float PeekTimer;                                               // 0x71c
};

// The player's controller
UCLASS()
class AHumanController : public APlayerController
{
	GENERATED_UCLASS_BODY()

	virtual void Possess(APawn* InPawn) override;                  // 0x12BB40
};
