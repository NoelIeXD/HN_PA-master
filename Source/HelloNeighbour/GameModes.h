// Game modes and the HUD: the gameplay mode (days, lighting presets, level state save/load), the project's default game
// mode, and the HUD with its small native GUI (crosshair, inventory, debug map, progress bar). Comments give the member
// offsets of the original Win64 build.

#pragma once

#include "HNTypes.h"
#include "GameModes.generated.h"

class AHuman;
class ASosed;
class AFlatObject;
class UInventoryComponent;

// ============================================================================================ native GUI of the HUD

// A GUI element (0x48 bytes): its position is relative to the parent and scaled by the parent's scale; children are
// drawn after it and ticked before it. Virtual functions keep the original vtable order (vtable 0x1417E4CB0).
class FHudElement
{
public:
	FHudElement();
	virtual ~FHudElement();                                        // slot 0 (FUN_1401094E0): deletes the children
	virtual void Draw(AHUD* HUD) {}                                // slot 1: before the children
	virtual void DrawPost(AHUD* HUD) {}                            // slot 2: after the children
	virtual void TickPost(float DeltaTime) {}                      // slot 3: after the children
	virtual void Tick(float DeltaTime) {}                          // slot 4: before the children
	virtual FVector2D GetMin() const;                              // slot 5 (0x125150): no own area
	virtual FVector2D GetMax() const;                              // slot 6 (0x1250C0)

	// Makes Child a child of this element (FUN_14010B600)
	void AddChild(FHudElement* Child);
	// Extent of the element and its children, in its own scale (FUN_14011A140, 11A200, 11A2C0, 11A380)
	float GetRight() const;
	float GetBottom() const;
	float GetLeft() const;
	float GetTop() const;
	// Screen position and scale through the parents (FUN_140119060, 1190A0, 1190E0, 119110)
	float GetScreenX() const;
	float GetScreenY() const;
	float GetScreenScaleX() const;
	float GetScreenScaleY() const;
	// Draws a visible element and its children (FUN_140116BD0)
	void DrawTree(AHUD* HUD);
	// Ticks an enabled element and its children, the last child first (FUN_140144BA0)
	void TickTree(float DeltaTime);

	FVector2D Position;                                            // 0x08
	FVector2D Scale;                                               // 0x10
	TArray<FHudElement*> Children;                                 // 0x18
	FHudElement* Parent;                                           // 0x28
	FVector2D FixedMin;                                            // 0x30: the extent when bFixedBounds
	FVector2D FixedMax;                                            // 0x38
	float Rotation;                                                // 0x40: degrees, around the center
	bool bFixedBounds;                                             // 0x44
	bool bVisible;                                                 // 0x45: drawn
	bool bEnabled;                                                 // 0x46: ticked
};

// A texture at its size (0x50 bytes, vtable 0x1417E4CE8)
class FHudImage : public FHudElement
{
public:
	FHudImage();
	virtual void Draw(AHUD* HUD) override;                         // 0x1244E0
	virtual FVector2D GetMin() const override;                     // 0x125170
	virtual FVector2D GetMax() const override;                     // 0x1250E0

	UTexture* Texture;                                             // 0x48
};

// The inventory: a background with four slots (up, left, right, down) showing the icons of the first four inventory
// items; the movement keys grow the picked slot (0xB0 bytes, vtable 0x1417F3670)
class FHudInventory : public FHudElement
{
public:
	FHudInventory();                                               // FUN_140107940
	virtual ~FHudInventory();                                      // FUN_14010A9D0
	virtual void TickPost(float DeltaTime) override;               // 0x128120

	// Shows the panel with the current items (FUN_140131C80)
	void Open();
	void Close();
	// Shows the icon of Items[Index] centered in its slot
	void SetIcon(int32 Index);

	UInventoryComponent* InventoryComponent;                       // 0x48
	TArray<AFlatObject*> Items;                                    // 0x50: the shown items
	FHudImage* Background;                                         // 0x60
	FHudElement* Slots[4];                                         // 0x68
	FHudImage* Icons[4];                                           // 0x88
	int32 Direction;                                               // 0xa8: the picked slot, -1 none
	int32 State;                                                   // 0xac: 0 choosing, 1 growing the picked slot, 2 picked
};

// Element list of the HUD (0x18 bytes); the original creates it empty and only deletes it
struct FHudScreen
{
	TArray<FHudElement*> Elements;
	UWorld* World;
};

// The gameplay HUD: crosshair, inventory, progress bar of key actions and the debug map (key M)
UCLASS()
class AGameplayHUD : public AHUD
{
	GENERATED_UCLASS_BODY()

	UFUNCTION(BlueprintCallable, Category = GameplayHUD)
	void SetShowGui(bool showGui);

	virtual void BeginPlay() override;                             // FUN_14010D510
	virtual void Tick(float DeltaSeconds) override;                // FUN_140135980
	virtual void DrawHUD() override;                               // FUN_140116C40
	virtual void BeginDestroy() override;                          // FUN_14010C7B0

	// Keeps a marker inside the debug map (FUN_140114460)
	void ClampToMap(FHudElement* Element);

	AHuman* Human;                                                 // 0x3e8
	ASosed* Sosed;                                                 // 0x3f0
	FHudScreen* Screen;                                            // 0x3f8
	FHudImage* Cross;                                              // 0x400
	FHudInventory* Inventory;                                      // 0x408
	FHudImage* SosedMarker;                                        // 0x410: red bar on the debug map
	FHudImage* HumanMarker;                                        // 0x418: green bar on the debug map
	float ProgressValue;                                           // 0x420: progress bar (0..1), hidden when negative
	bool bShowGui;                                                 // 0x424
	bool bDebugMap;                                                // 0x425
};

// The game mode of the level: counts the days ("phases"), picks a lighting preset for each and resets the level and the
// Neighbor at the start of a day
UCLASS()
class AModeGameplay : public AGameMode
{
	GENERATED_UCLASS_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = ModeGameplay)
	USoundAttenuation* defaultSoundAttenuation;                    // 0x3d0

	// Starts the next day (= NextPhase)
	UFUNCTION(BlueprintCallable, Category = ModeGameplay)
	void EndSession();

	// The current lighting preset (read by the sky sphere Blueprint)
	UFUNCTION(BlueprintCallable, Category = ModeGameplay)
	FLighting GetLighting();

	UFUNCTION(BlueprintCallable, Category = ModeGameplay)
	int32 GetLightingIndex();

	virtual void BeginPlay() override;                             // FUN_14010DA20
	virtual void Tick(float DeltaSeconds) override;                // FUN_140138800

	// Next day: another random lighting preset (0-3), the Neighbor restarts, the player wakes up at the player start,
	// doors close, objects go back to their places, broken windows are repaired and the trapper sets new traps
	// (0x117A40)
	void NextPhase();
	// Applies a preset to the level's directional light, sky light, atmospheric fog and wind (FUN_14010BCB0)
	void SetLighting(const FLighting& Lighting);
	// Debug keys 0/9: writes/reads the objects (class names and states) to/from a file (FUN_14012F440, FUN_140120620)
	void SaveLevelState(const FString& Path);
	void LoadLevelState(const FString& Path);

	AHuman* Human;                                                 // 0x3d8
	int32 Phase;                                                   // 0x3e0
	int32 LightingIndex;                                           // 0x3e4
	FLighting Lightings[5];                                        // 0x3e8: night, morning, day, evening, dream
};

// The project's default game mode (from the C++ template)
UCLASS()
class AHelloNeighbourGameMode : public AGameMode
{
	GENERATED_UCLASS_BODY()
};
