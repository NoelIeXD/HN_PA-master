// The Neighbor's own navigation grid: cells where a character fits, linked to their neighbors, to the ends of nav link
// proxies and through doors. Movable objects standing in cells make the search avoid or remove them. Comments give the
// member offsets of the original Win64 build.

#pragma once

#include "HNTypes.h"
#include "PathManager.generated.h"

class AFlatObject;
class AFlatDoor;
struct FHNCell;

// A link to a neighboring cell; door links lead through a door wing (0x18 bytes)
struct FHNCellLink
{
	FHNCell* Cell;
	AFlatDoor* Door;
	int32 DoorPart;
};

// A cell where a character can stand (0x70 bytes)
struct FHNCell
{
	FVector Location;                                              // 0x00: half a cell (+2) above the floor
	TArray<AFlatObject*> Objects;                                  // 0x18: movable obstacles standing in the cell
	TArray<AFlatDoor*> Doors;                                      // 0x28: closed doors on the cell's links
	FIntVector Index;                                              // 0x38
	TArray<FHNCellLink> Links;                                     // 0x48
	int32 Type;                                                    // 0x58: 0 standing, 1 crouching only, 2 window, 3 blocked
	float Cost;                                                    // 0x5c: search
	FHNCell* Parent;                                               // 0x60: search
	bool bBlocked;                                                 // 0x68: a large object or a boarded window
	bool bStartObject;                                             // 0x69: search: shares an obstacle with the start cell
	bool bSpecial;                                                 // 0x6a: a window or a mechanic
	bool bTargetObject;                                            // 0x6b: search: shares an obstacle with the target cell

	FHNCell()
		: Location(FVector::ZeroVector), Index(0, 0, 0), Type(0), Cost(0.f), Parent(nullptr), bBlocked(false)
		, bStartObject(false), bSpecial(false), bTargetObject(false)
	{}
};

// A point of a path (0x10 bytes)
struct FHNPathPoint
{
	FVector Location;                                              // on the floor
	int32 Type;                                                    // the cell type
};

// Something in the way of a path: a closed door, the chair locking it, or an object to push or take away (0x18 bytes)
struct FHNHindrance
{
	AFlatObject* Object;
	FVector Location;
};

// A path found by the grid (0x28 bytes)
struct FHNPath
{
	TArray<FHNPathPoint> Points;                                   // 0x00
	TArray<FHNHindrance> Hindrances;                               // 0x10
	float Value;                                                   // 0x20: compared when choosing between paths (never set)

	FHNPath() : Value(0.f) {}
};

UCLASS()
class APathManager : public AActor
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	FVector cellSize;                                              // 0x2f0

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	float surfaceAngle;                                            // 0x2fc

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	float surfaceMaxHeight;                                        // 0x300

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	bool showCells;                                                // 0x304

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	bool showPaths;                                                // 0x305

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	float characterCapsuleHalfHeight;                              // 0x308

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	float characterCrouchCapsuleHalfHeight;                        // 0x30c

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = PathManager)
	float characterCapsuleRadius;                                  // 0x310

	virtual void FinishDestroy() override;                         // 0x118FC0
	virtual void Tick(float DeltaSeconds) override;                // 0x138F70

	// Builds the grid inside the level's nav mesh bounds volumes (0x11B370)
	void BuildGrid();
	// Sweeps a capsule down onto the floor below Location; false when there is no floor within a cell (0x110530)
	bool FloorProbe(FHitResult& OutHit, const FVector& Location, bool bStanding);
	// Does a standing/crouching capsule fit at Location without a door in the way (0x110800)
	bool CapsuleFits(TArray<FOverlapResult>& OutOverlaps, const FVector& Location, bool bStanding, bool bDynamic);
	// The cell around Location within Radius, preferring cells on the same level (0x110AB0)
	FHNCell* FindCell(const FVector& Location, float Radius);
	// The cells on both sides of a door wing (0x1101D0)
	void GetDoorCells(AFlatDoor* Door, int32 Part, FHNCell*& OutFront, FHNCell*& OutBack);
	// Indices of the cells a primitive covers, and the door cells of a door (0x110E30)
	void GetPrimitiveCells(UPrimitiveComponent* Primitive, TArray<FIntVector>& OutCells);
	// Re-evaluates the obstacles of the cells (0x1112E0)
	void UpdateCells(const TArray<FIntVector>& Indices);
	// Searches the cells from From to To; bStrict avoids every obstacle (0x12A2A0)
	bool SearchCells(FHNCell* From, FHNCell* To, bool bAggressive, bool bStrict, TArray<FHNCell*>& OutCells, float& OutCost);
	// 0 no path, 1 a free path, 2 a path up to a hindrance (0x128C50)
	int32 FindPath(FHNCell* From, FHNCell* To, bool bAggressive, FHNPath& OutPath);
	// Path to one of the object's use points (or to the object) (0x129B90)
	int32 FindPathToObject(const FVector& From, AFlatObject* Object, bool bAggressive, FHNPath& OutPath);
	void CellsToPath(const TArray<FHNCell*>& InCells, FHNPath& OutPath); // 0x12AC70
	// Drops points on straight lines and points a capsule can skip (0x12AD80)
	void SmoothPath(FHNPath& Path);
	// Grid index of the floor cell below Location (0x110450)
	FIntVector GetGroundIndex(const FVector& Location);
	// Is the index inside the grid (0x110DD0)
	bool HasCell(const FIntVector& Index);
	FHNCell*& GetCell(int32 X, int32 Y, int32 Z) { return Cells[(Z * GridSize.Y + Y) * GridSize.X + X]; }

	FVector GridMin;                                               // 0x314
	FIntVector GridSize;                                           // 0x320
	TArray<FHNCell*> Cells;                                        // 0x330
	int32 BuildStep;                                               // 0x340: the grid is built on the fourth tick
	float LastChangeTime;                                          // 0x344: when an obstacle last changed
};
