// The Neighbor's brain: a tree of plain C++ behaviors. ASosed::Root is the root; every behavior first updates its
// sub-behavior (Child) and then itself, and is finished when bFinished is set. Comments give the original vtables
// (RVA), member offsets and function RVAs of HelloNeighbour-Win64-Shipping.exe.

#pragma once

#include "HNTypes.h"
#include "PathManager.h"

class ASosed;
class AFlatObject;
class AFlatDoor;
class AFlatWindow;
class AFlatStand;
class AFlatBread;
class AFlatTV;
class AFlatBed;
class AFlatCupboard;
class AFlatMantrap;
class ATrapper;
struct FTrapperEntry;

// Base of every behavior (vtable 017E8AF0, 0x30 bytes). The "Test" root of ASosedController is a plain FBehavior.
class FBehavior
{
public:
	FBehavior(ASosed* InSosed, const TCHAR* InName);
	virtual ~FBehavior();                                                                         // slot 0, 0x10A2E0
	virtual void Update(float DeltaSeconds);                                                      // slot 1, 0x144810
	virtual bool CanBeInterrupted();                                                              // slot 2, 0x120230
	virtual void OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source); // slot 3, 0x126B70
	virtual void OnObjectMoved(AFlatObject* Object);                                              // slot 4, 0x127260
	virtual void OnGameAction(const FString& Action);                                             // slot 5, 0x1250A0

	// Deletes the sub-behavior and replaces it (0x1310B0)
	void SetChild(FBehavior* NewChild);
	// "Round1" -> "EatApple" -> "ComplexMove": shown on screen while the Neighbor's bDebugBehaviors is set (0x119290)
	FString GetDebugPath() const;

	ASosed* Sosed;                                                 // 0x08
	FBehavior* Child;                                              // 0x10
	bool bFinished;                                                // 0x18
	FString Name;                                                  // 0x20

protected:
	// The forwarding every behavior starts with: the sub-behavior is updated (or told) unless this one is finished.
	// They return false when the call replaced the Neighbor's whole behavior tree (ASosed::RootSerial changed): this
	// behavior is deleted then and must return without touching itself. (The original goes on with the deleted
	// behavior in that case.)
	bool UpdateChild(float DeltaSeconds);
	bool NoiseChild(ESoundCategory::Type Category, const FVector& Location, AActor* Source);
	bool ObjectMovedChild(AFlatObject* Object);
	bool GameActionChild(const FString& Action);
};

// Waits Time seconds (vtable 017E8B80, 0x38 bytes)
class FBehWait : public FBehavior
{
public:
	FBehWait(ASosed* InSosed, float InTime);                       // 0x107340
	virtual void Update(float DeltaSeconds) override;              // 0x144830

	float Time;                                                    // 0x30
};

// Plays an animation Count times (forever when negative); bAutoDefault goes back to the animation Blueprint when
// the behavior is deleted (vtable 017E8C40, 0x40 bytes)
class FBehAnim : public FBehavior
{
public:
	FBehAnim(ASosed* InSosed, UAnimationAsset* InAnim, int32 InCount, bool bInAutoDefault); // 0x100470
	virtual ~FBehAnim();                                           // 0x10A240
	virtual void Update(float DeltaSeconds) override;              // 0x13B070

	int32 Count;                                                   // 0x30
	bool bAutoDefault;                                             // 0x34
	UAnimationAsset* Anim;                                         // 0x38
};

// Walks along a path of the grid, jumping out of windows (vtable 017E8B20, 0x80 bytes)
class FBehSimpleMove : public FBehavior
{
public:
	FBehSimpleMove(ASosed* InSosed, const FVector& InLocation);    // 0x106CB0
	FBehSimpleMove(ASosed* InSosed, const FVector& InLocation, const FHNPath& InPath, int32 Result);    // 0x106DD0
	FBehSimpleMove(ASosed* InSosed, AFlatObject* InObject, const FHNPath& InPath, int32 Result);       // 0x106F00
	virtual void Update(float DeltaSeconds) override;              // 0x143F70
	virtual bool CanBeInterrupted() override;                      // 0x1200F0

	// Takes the given path or searches one (0x115A00)
	void Init(AFlatObject* InObject, bool bInObject, const FVector& InLocation, const FHNPath* InPath, int32 Result);
	// Starts a jump when the current point is a window cell or follows one (0x1120E0)
	void CheckJump();
	// The current point is reached (0x1326C0)
	void NextPoint();

	AFlatObject* Object;                                           // 0x30
	FVector Location;                                              // 0x38
	bool bObject;                                                  // 0x44
	int32 State;                                                   // 0x48: 0 walking, 1 arrived, 2 no path
	int32 PointIndex;                                              // 0x4c
	FHNPath Path;                                                  // 0x50
	bool bJumping;                                                 // 0x78
	int32 JumpIndex;                                               // 0x7c
};

// Goes to a place or to an object, dealing with what is in the way: doors are opened, chairs pushed aside, windows
// crashed; the path is searched again whenever an obstacle changed (vtable 017E8B50, 0x98 bytes)
class FBehComplexMove : public FBehavior
{
public:
	FBehComplexMove(ASosed* InSosed, const FVector& InLocation);                // 0x101A80
	FBehComplexMove(ASosed* InSosed, const FVector& InLocation, float InYaw);   // 0x101BB0: turns to Yaw at the end
	FBehComplexMove(ASosed* InSosed, AFlatObject* InObject);                    // 0x101CE0: to the nearest use point
	FBehComplexMove(ASosed* InSosed, AActor* InTarget);                         // 0x101E10: to where the actor is now
	virtual void Update(float DeltaSeconds) override;              // 0x13D5E0
	virtual bool CanBeInterrupted() override;                      // 0x1200B0

	// Searches the path and starts walking it (0x1149B0)
	void Plan(AFlatObject* InObject, bool bInObject, const FVector& InLocation, float InYaw, bool bInYaw);
	// bDebugPath: lines, points and hindrances of the path (0x14A400)
	void DrawPath();

	FVector Location;                                              // 0x30
	float Yaw;                                                     // 0x3c
	bool bYaw;                                                     // 0x40
	AFlatObject* Object;                                           // 0x48
	bool bObject;                                                  // 0x50
	float LastChangeTime;                                          // 0x54: APathManager::LastChangeTime when planned
	FHNPath Path;                                                  // 0x58
	int32 State;                                                   // 0x80: 0 arrived, 1 no path, 2 to the hindrance, 3 hindrance, 4 walking, 5 waiting
	float Timer;                                                   // 0x84
	AFlatObject* HindranceObject;                                  // 0x88
	APathManager* PathManager;                                     // 0x90
};

// Jumps (out of a window) to Target on a ballistic curve (vtable 017E90F0, 0x70 bytes)
class FBehJump : public FBehavior
{
public:
	FBehJump(ASosed* InSosed, const FVector& InTarget, float InHeight); // 0x104410
	virtual ~FBehJump();                                           // 0x10A6C0
	virtual void Update(float DeltaSeconds) override;              // 0x140300

	int32 State;                                                   // 0x30: 0 start, 1 flying, 2 landing
	float Height;                                                  // 0x34
	FVector Target;                                                // 0x38
	FVector Start;                                                 // 0x44
	float VerticalSpeed;                                           // 0x50
	float HorizontalSpeed;                                         // 0x54
	float TotalTime;                                               // 0x58
	float Time;                                                    // 0x5c
	FVector Direction;                                             // 0x60
};

// Gets past an obstacle: opens a door (after pushing away the chair locking it), pushes a medium object aside or
// puts any other object back to its level placement (vtable 017E8C10, 0x48 bytes)
class FBehHindrance : public FBehavior
{
public:
	FBehHindrance(ASosed* InSosed, AFlatObject* InObject);         // 0x103DE0
	virtual void Update(float DeltaSeconds) override;              // 0x13F530

	void Init(AFlatObject* InObject);                              // 0x1151B0

	AFlatObject* Object;                                           // 0x30
	AFlatDoor* Door;                                               // 0x38
	int32 State;                                                   // 0x40: 0 waiting, 1 opening the door, 2 the chair
	float Timer;                                                   // 0x44
};

// Throws the nearest small or medium glass-breaking object through a window that blocks his path
// (vtable 017E9270, 0x58 bytes)
class FBehCrashWindow : public FBehavior
{
public:
	FBehCrashWindow(ASosed* InSosed, AFlatWindow* InWindow, const FVector& InLocation); // 0x101FB0
	virtual void Update(float DeltaSeconds) override;              // 0x13D890

	int32 State;                                                   // 0x30
	AFlatObject* Object;                                           // 0x38
	AFlatWindow* Window;                                           // 0x40
	FVector Location;                                              // 0x48
};

// Looks around for Time seconds, turning the head to a random direction every half second; first walks to Location
// when given one (vtable 017E8BE0, 0x40 bytes)
class FBehLookAround : public FBehavior
{
public:
	FBehLookAround(ASosed* InSosed, const FVector& InLocation, float InTime); // 0x104C90
	FBehLookAround(ASosed* InSosed, float InTime);                 // 0x104DD0
	virtual ~FBehLookAround();                                     // 0x10A6F0
	virtual void Update(float DeltaSeconds) override;              // 0x140500

	int32 State;                                                   // 0x30
	float Time;                                                    // 0x34
	float TurnTimer;                                               // 0x38
};

// Waits a minute at the ambush marker (vtable 017E90C0, 0x38 bytes)
class FBehAmbush : public FBehavior
{
public:
	FBehAmbush(ASosed* InSosed);                                   // 0x100170
	virtual void Update(float DeltaSeconds) override;              // 0x13AFC0

	int32 State;                                                   // 0x30
};

// Chases the player, throws tomatoes and mantraps at him and catches him within 1.2 m (vtable 017E8BB0, 0x40 bytes)
class FBehAttack : public FBehavior
{
public:
	FBehAttack(ASosed* InSosed);                                   // 0x1005A0
	virtual ~FBehAttack();                                         // 0x10A270
	virtual void Update(float DeltaSeconds) override;              // 0x13B0E0

	int32 State;                                                   // 0x30: 0 chasing, 1 to the last place seen, 2 looking around, 3 caught
	float ChaseTimer;                                              // 0x34
	float LostTimer;                                               // 0x38
	float ThrowTimer;                                              // 0x3c
};

// Looks under a bed and catches the player hiding there (vtable 017E9180, 0x40 bytes)
class FBehCheckBed : public FBehavior
{
public:
	FBehCheckBed(ASosed* InSosed, AFlatBed* InBed);                // 0x100710
	virtual ~FBehCheckBed();                                       // 0x10A340
	virtual void Update(float DeltaSeconds) override;              // 0x13C290

	int32 State;                                                   // 0x30
	AFlatBed* Bed;                                                 // 0x38
};

// Opens a cupboard and catches the player hiding inside (vtable 017E9150, 0x40 bytes)
class FBehCheckCupboard : public FBehavior
{
public:
	FBehCheckCupboard(ASosed* InSosed, AFlatCupboard* InCupboard); // 0x100850
	virtual ~FBehCheckCupboard();                                  // 0x10A370
	virtual void Update(float DeltaSeconds) override;              // 0x13C6A0

	void Catch();                                                  // 0x132240

	int32 State;                                                   // 0x30
	AFlatCupboard* Cupboard;                                       // 0x38
};

// Goes to the exit door and hunts when its keypad was opened (vtable 017E91E0, 0x38 bytes)
class FBehCheckExit : public FBehavior
{
public:
	FBehCheckExit(ASosed* InSosed);                                // 0x100990
	virtual void Update(float DeltaSeconds) override;              // 0x13C880

	int32 State;                                                   // 0x30
};

// Takes the bucket and the mop and washes the floor of a room (vtable 017E9060, 0x58 bytes)
class FBehCleanFloor : public FBehavior
{
public:
	FBehCleanFloor(ASosed* InSosed);                               // 0x100BB0: a random room, the nearest bucket and mop
	FBehCleanFloor(ASosed* InSosed, AFlatObject* InBucket, AFlatObject* InMop, const FVector& InRoomLocation); // 0x101090
	virtual ~FBehCleanFloor();                                     // 0x10A3A0
	virtual void Update(float DeltaSeconds) override;              // 0x13CB10

	void Init(AFlatObject* InBucket, AFlatObject* InMop, const FVector& InRoomLocation); // 0x114930

	int32 State;                                                   // 0x30
	AFlatObject* Bucket;                                           // 0x38
	AFlatObject* Mop;                                              // 0x40
	FVector RoomLocation;                                          // 0x48
	int32 Count;                                                   // 0x54
};

// Waters a flower and the flowers next to it (vtable 017E9000, 0x50 bytes)
class FBehCleanPourFlowers : public FBehavior
{
public:
	FBehCleanPourFlowers(ASosed* InSosed);                         // 0x1011A0
	virtual void Update(float DeltaSeconds) override;              // 0x13D050

	int32 State;                                                   // 0x30
	AFlatObject* WateringCan;                                      // 0x38
	TArray<AFlatObject*> Flowers;                                  // 0x40: watered from the last one
};

// Cleans up tomato trash with the bucket (vtable 017E9030, 0x48 bytes)
class FBehCleanTomatoTrash : public FBehavior
{
public:
	FBehCleanTomatoTrash(ASosed* InSosed, AFlatObject* InTrash);   // 0x101850
	virtual void Update(float DeltaSeconds) override;              // 0x13D420

	int32 State;                                                   // 0x30
	AFlatObject* Bucket;                                           // 0x38
	AFlatObject* Trash;                                            // 0x40
};

// Day 8: the giant Neighbor at the player's window (vtable 017E92A0, 0x40 bytes)
class FBehDream : public FBehavior
{
public:
	FBehDream(ASosed* InSosed);                                    // 0x102350
	virtual ~FBehDream();                                          // 0x10A4C0
	virtual void Update(float DeltaSeconds) override;              // 0x13DCC0

	int32 State;                                                   // 0x30
	AFlatWindow* Window;                                           // 0x38
};

// Eats a toast or an apple (vtable 017E8F70, 0x30 bytes)
class FBehEat : public FBehavior
{
public:
	FBehEat(ASosed* InSosed);                                      // 0x1026B0
	virtual void Update(float DeltaSeconds) override;              // 0x13E860
};

// Sleeps or relaxes; compiled to the same code as FBehEat and shares its vtable (0x30 bytes)
class FBehEnergy : public FBehavior
{
public:
	FBehEnergy(ASosed* InSosed);                                   // 0x1032D0
	virtual void Update(float DeltaSeconds) override;              // 0x13E860
};

// Takes an apple from the fridge and eats it at the table (vtable 017E8EE0, 0x58 bytes)
class FBehEatApple : public FBehavior
{
public:
	FBehEatApple(ASosed* InSosed);                                 // 0x102810
	virtual ~FBehEatApple();                                       // 0x10A4F0
	virtual void Update(float DeltaSeconds) override;              // 0x13E160

	int32 State;                                                   // 0x30
	AFlatStand* Fridge;                                            // 0x38
	AFlatObject* Table;                                            // 0x40
	AFlatObject* Chair;                                            // 0x48
	AFlatObject* Apple;                                            // 0x50
};

// Toasts a slice of bread and eats it at the table (vtable 017E8F40, 0x60 bytes)
class FBehEatTost : public FBehavior
{
public:
	FBehEatTost(ASosed* InSosed);                                  // 0x102D70
	virtual ~FBehEatTost();                                        // 0x10A520
	virtual void Update(float DeltaSeconds) override;              // 0x13E4E0

	int32 State;                                                   // 0x30
	AFlatObject* Table;                                            // 0x38
	AFlatObject* Toaster;                                          // 0x40
	AFlatObject* Chair;                                            // 0x48
	AFlatObject* Slice;                                            // 0x50
	AFlatBread* Bread;                                             // 0x58
};

// Exercises in the nearest room (vtable 017E8E80, 0x38 bytes)
class FBehFunJerks : public FBehavior
{
public:
	FBehFunJerks(ASosed* InSosed);                                 // 0x103430
	virtual void Update(float DeltaSeconds) override;              // 0x13E8A0

	int32 State;                                                   // 0x30
	float Time;                                                    // 0x34
};

// Sits on the chair next to the radio (vtable 017E8EB0, 0x50 bytes)
class FBehFunListenRadio : public FBehavior
{
public:
	FBehFunListenRadio(ASosed* InSosed);                           // 0x1035E0: 10 seconds
	FBehFunListenRadio(ASosed* InSosed, float InTime);             // 0x1036E0
	virtual ~FBehFunListenRadio();                                 // 0x10A550
	virtual void Update(float DeltaSeconds) override;              // 0x13EA40

	void Init(float InTime);                                       // 0x114E60

	int32 State;                                                   // 0x30
	AFlatObject* Radio;                                            // 0x38
	AFlatObject* Chair;                                            // 0x40
	float Time;                                                    // 0x48
};

// Sits on a chair and reads (vtable 017E8E20, 0x48 bytes)
class FBehFunNewspaper : public FBehavior
{
public:
	FBehFunNewspaper(ASosed* InSosed);                             // 0x1037E0: 10 seconds
	FBehFunNewspaper(ASosed* InSosed, float InTime);               // 0x1038D0
	virtual ~FBehFunNewspaper();                                   // 0x10A580
	virtual void Update(float DeltaSeconds) override;              // 0x13EB30

	int32 State;                                                   // 0x30
	AFlatObject* Chair;                                            // 0x38
	float Time;                                                    // 0x40
};

// Switches the TV on, watches it from the bed and switches it off (vtable 017E8E50, 0x68 bytes)
class FBehFunWatchTV : public FBehavior
{
public:
	FBehFunWatchTV(ASosed* InSosed);                               // 0x1039D0: the nearest TV and its bed
	FBehFunWatchTV(ASosed* InSosed, AFlatTV* InTV, AFlatObject* InBed, float InTime); // 0x103CC0
	virtual ~FBehFunWatchTV();                                     // 0x10A5B0
	virtual void Update(float DeltaSeconds) override;              // 0x13EDF0

	void Init(AFlatTV* InTV, AFlatObject* InBed, float InTime);    // 0x1150C0

	int32 State;                                                   // 0x30
	AFlatTV* TV;                                                   // 0x38
	AFlatObject* Bed;                                              // 0x40
	float RandomTimer;                                             // 0x48
	TArray<int32> Anims;                                           // 0x50: the random animations not played yet
	float Time;                                                    // 0x60
};

// Searches the house: patrols, walks around, waits in ambush, then goes back to idle (vtable 017E8DF0, 0x48 bytes)
class FBehHunt : public FBehavior
{
public:
	FBehHunt(ASosed* InSosed);                                     // 0x103EE0
	virtual ~FBehHunt();                                           // 0x10A5E0
	virtual void Update(float DeltaSeconds) override;              // 0x13FAD0
	virtual void OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source) override; // 0x1264A0
	virtual void OnObjectMoved(AFlatObject* Object) override;      // 0x126B90

	ATrapper* Trapper;                                             // 0x30
	int32 Count;                                                   // 0x38
	int32 MaxCount;                                                // 0x3c
	int32 State;                                                   // 0x40: 0 patrol, 1/2 reaction, 3 walk around, 4 ambush
};

// Everyday life after the tool and the key: random chores (vtable 017E9090, 0x48 bytes)
class FBehIdle : public FBehavior
{
public:
	FBehIdle(ASosed* InSosed);                                     // 0x1040A0
	virtual ~FBehIdle();                                           // 0x10A650
	virtual void Update(float DeltaSeconds) override;              // 0x13FC30
	virtual void OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source) override; // 0x1265B0
	virtual void OnObjectMoved(AFlatObject* Object) override;      // 0x126D30

	int32 State;                                                   // 0x30
	ATrapper* Trapper;                                             // 0x38
	float NoiseTimer;                                              // 0x40
};

// Goes to a radio and switches it off (vtable 017E91B0, 0x38 bytes)
class FBehInteractOff : public FBehavior
{
public:
	FBehInteractOff(ASosed* InSosed, AFlatObject* InObject);       // 0x1041F0
	virtual void Update(float DeltaSeconds) override;              // 0x13FF30

	AFlatObject* Object;                                           // 0x30
};

// Runs straight at the player while nothing is in between (vtable 017E9120, 0x38 bytes)
class FBehIntercept : public FBehavior
{
public:
	FBehIntercept(ASosed* InSosed);                                // 0x104320
	virtual void Update(float DeltaSeconds) override;              // 0x13FF80

	// The player's feet are on the grid and nothing on the FlatObject channel is in between (0x1117D0)
	bool CanIntercept();
	// The player's location half a capsule lower (0x11ABF0)
	FVector GetInterceptPoint();

	APathManager* PathManager;                                     // 0x30
};

// Caught in a mantrap: struggles free and hunts (vtable 017E8C70, 0x38 bytes)
class FBehMantrap : public FBehavior
{
public:
	FBehMantrap(ASosed* InSosed, AFlatMantrap* InMantrap);         // 0x104F10
	virtual void Update(float DeltaSeconds) override;              // 0x140610

	AFlatMantrap* Mantrap;                                         // 0x30
};

// Carries an object to a place (vtable 017E9210, 0x50 bytes)
class FBehMoveObject : public FBehavior
{
public:
	FBehMoveObject(ASosed* InSosed, AFlatObject* InObject, const FVector& InLocation); // 0x105050
	virtual void Update(float DeltaSeconds) override;              // 0x140680

	int32 State;                                                   // 0x30
	AFlatObject* Object;                                           // 0x38
	FVector Location;                                              // 0x40
};

// Goes to an object and stands it upright (vtable 017E8D00, 0x38 bytes)
class FBehPrepareObject : public FBehavior
{
public:
	FBehPrepareObject(ASosed* InSosed, AFlatObject* InObject);     // 0x1051A0
	virtual void Update(float DeltaSeconds) override;              // 0x140750

	AFlatObject* Object;                                           // 0x30
};

// Carries the chair next to the table back to where he last saw it (vtable 017E8F10, 0x50 bytes)
class FBehPrepareTable : public FBehavior
{
public:
	FBehPrepareTable(ASosed* InSosed, AFlatObject* InTable);       // 0x1052D0
	virtual void Update(float DeltaSeconds) override;              // 0x140910

	int32 State;                                                   // 0x30
	AFlatObject* Table;                                            // 0x38
	AFlatObject* Chair;                                            // 0x40
};

// Runs to a door or window that was moved, looks around, goes through and looks around again
// (vtable 017E8D30, 0x48 bytes)
class FBehReactionPassage : public FBehavior
{
public:
	FBehReactionPassage(ASosed* InSosed, AFlatDoor* InDoor);       // 0x1053D0
	FBehReactionPassage(ASosed* InSosed, AFlatWindow* InWindow);   // 0x105830
	virtual ~FBehReactionPassage();                                // 0x10A760
	virtual void Update(float DeltaSeconds) override;              // 0x140B70

	int32 State;                                                   // 0x30
	FVector Target;                                                // 0x34: the far side
	float Yaw;                                                     // 0x40
};

// Searches the spots of the trap placer around a moved object, most likely first (vtable 017E8D60, 0x48 bytes)
class FBehReactionPoint : public FBehavior
{
public:
	FBehReactionPoint(ASosed* InSosed, AFlatObject* InObject);     // 0x105DE0
	virtual ~FBehReactionPoint();                                  // 0x10A7D0
	virtual void Update(float DeltaSeconds) override;              // 0x140CE0

	void Init(const FVector& Location);                            // 0x115470
	void NextSearchPoint();                                        // 0x146960

	int32 State;                                                   // 0x30
	TArray<FTrapperEntry*> Points;                                 // 0x38
};

// Sits on the bed for Time seconds (vtable 017E8FA0, 0x48 bytes)
class FBehRelaxation : public FBehavior
{
public:
	FBehRelaxation(ASosed* InSosed);                               // 0x105F70: 10 seconds
	FBehRelaxation(ASosed* InSosed, float InTime);                 // 0x106070
	virtual void Update(float DeltaSeconds) override;              // 0x140F40

	void Init(float InTime);                                       // 0x115890

	int32 State;                                                   // 0x30
	AFlatObject* Target;                                           // 0x38
	float Time;                                                    // 0x40
};

// Repairs the car for Time seconds (vtable 017E9240, 0x48 bytes)
class FBehRepairCar : public FBehavior
{
public:
	FBehRepairCar(ASosed* InSosed, float InTime);                  // 0x106170
	virtual ~FBehRepairCar();                                      // 0x10A850
	virtual void Update(float DeltaSeconds) override;              // 0x141070

	int32 State;                                                   // 0x30
	AFlatObject* Car;                                              // 0x38
	float Time;                                                    // 0x40
};

// The first round: waits near the exit until the player comes close, then attacks (vtable 017E92D0, 0x40 bytes)
class FBehRound0 : public FBehavior
{
public:
	FBehRound0(ASosed* InSosed);                                   // 0x106390
	virtual void Update(float DeltaSeconds) override;              // 0x141220

	int32 State;                                                   // 0x30
	AFlatDoor* ExitDoor;                                           // 0x38
};

// Shared base of FBehRound1 and FBehRound2 (vtable 017E9300; the name is made up, the exe does not store it). Its
// Update attacks when the player is seen a second after a noise or is spotted inside the house area; both rounds
// override it with their own copy.
class FBehRoundBase : public FBehavior
{
public:
	FBehRoundBase(ASosed* InSosed, const TCHAR* InName);
	virtual void Update(float DeltaSeconds) override;              // 0x13C160

	ATrapper* BaseTrapper;                                         // 0x30
	float BaseNoiseTimer;                                          // 0x38 (never set in the original)
};

// Rounds of the first eight days (vtable 017E9330, 0x68 bytes)
class FBehRound1 : public FBehRoundBase
{
public:
	FBehRound1(ASosed* InSosed);                                   // 0x106650
	virtual void Update(float DeltaSeconds) override;              // 0x141440
	virtual void OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source) override; // 0x126750
	virtual void OnGameAction(const FString& Action) override;     // 0x124830

	// Watches TV from the round1 bed (0x149EA0)
	void StartWatchTV();

	int32 State;                                                   // 0x40
	ATrapper* Trapper;                                             // 0x48
	float NoiseTimer;                                              // 0x50 (not set by the original constructor)
	bool bBackdoor;                                                // 0x54
	bool bTakeTool;                                                // 0x55
	bool bTakeUltraviolet;                                         // 0x56
	float TomatoTimer;                                             // 0x58 (not set by the original constructor)
	float Elapsed;                                                 // 0x5c
	float UltravioletTimer;                                        // 0x60
};

// Rounds of the next eight days (vtable 017E9360, 0x60 bytes)
class FBehRound2 : public FBehRoundBase
{
public:
	FBehRound2(ASosed* InSosed);                                   // 0x1067E0
	virtual void Update(float DeltaSeconds) override;              // 0x142390
	virtual void OnNoise(ESoundCategory::Type Category, const FVector& Location, AActor* Source) override; // 0x126960
	virtual void OnGameAction(const FString& Action) override;     // 0x124A90

	void StartRepairCar();                                         // 0x12EF20

	int32 State;                                                   // 0x40
	ATrapper* Trapper;                                             // 0x48
	float NoiseTimer;                                              // 0x50 (not set by the original constructor)
	bool bBoxA;                                                    // 0x54
	bool bBoxG;                                                    // 0x55
	bool bTakeTool;                                                // 0x56
};

// Patrols groups of the trap placer's spots, the least likely group first (vtable 017E8D90, 0x60 bytes)
class FBehSearchPatrul : public FBehavior
{
public:
	FBehSearchPatrul(ASosed* InSosed);                             // 0x106960
	virtual void Update(float DeltaSeconds) override;              // 0x143DA0

	// Takes the least likely spot and the spots within 5 m of it (0x122780)
	void BuildGroup();
	void NextSearchPoint();                                        // 0x146AD0

	int32 State;                                                   // 0x30
	TArray<FTrapperEntry*> Remaining;                              // 0x38
	TArray<FTrapperEntry*> Group;                                  // 0x48
	int32 Count;                                                   // 0x58
	int32 MaxCount;                                                // 0x5c
};

// Walks along all the trap placer's spots, starting at the most likely one (vtable 017E8DC0, 0x48 bytes)
class FBehSearchPerambulation : public FBehavior
{
public:
	FBehSearchPerambulation(ASosed* InSosed);                      // 0x106BB0
	virtual void Update(float DeltaSeconds) override;              // 0x143E90

	void BuildList();                                              // 0x122B50
	void NextSearchPoint();                                        // 0x146C50

	int32 State;                                                   // 0x30
	TArray<FTrapperEntry*> Points;                                 // 0x38
};

// Sleeps in the bed for 10 seconds; he does not watch while asleep (vtable 017E8FD0, 0x40 bytes)
class FBehSleep : public FBehavior
{
public:
	FBehSleep(ASosed* InSosed);                                    // 0x107030
	virtual ~FBehSleep();                                          // 0x10A9A0
	virtual void Update(float DeltaSeconds) override;              // 0x144670

	int32 State;                                                   // 0x30
	AFlatObject* Bed;                                              // 0x38
};

// Takes a bath (vtable 017E8CD0, 0x40 bytes)
class FBehWashBody : public FBehavior
{
public:
	FBehWashBody(ASosed* InSosed);                                 // 0x107440
	virtual void Update(float DeltaSeconds) override;              // 0x144890

	int32 State;                                                   // 0x30
	AFlatObject* Bath;                                             // 0x38
};

// Washes his hands (vtable 017E8CA0, 0x40 bytes)
class FBehWashHand : public FBehavior
{
public:
	FBehWashHand(ASosed* InSosed);                                 // 0x107660: the nearest washbasin
	FBehWashHand(ASosed* InSosed, AFlatObject* InWashbasin);       // 0x107840
	virtual void Update(float DeltaSeconds) override;              // 0x144AE0

	void Init(AFlatObject* InWashbasin);                           // 0x116470

	int32 State;                                                   // 0x30
	AFlatObject* Washbasin;                                        // 0x38
};
