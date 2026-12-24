// Hello Neighbor pre-alpha (October 2015) - the game module "HelloNeighbour", ported to source for Unreal Engine 4.8.
//
// Ported from HelloNeighbour-Win64-Shipping.exe: class/struct/enum/property/function names, types and specifiers come
// from the game's reflection data; native members, constants, timings and control flow come from the decompiled and
// disassembled machine code. Comments carry the RVA of the original function (FUN_14xxxxxxx = unnamed in the exe) and
// the original member offsets, so every function can be checked against HelloNeighbor_Decompiled/NativeCode.

#pragma once

#include "Engine.h"
#include "EngineUtils.h"
#include "ParticleDefinitions.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "HNTypes.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHelloNeighbour, Log, All);

// Collision channels of the project (Config/DefaultEngine.ini, [/Script/Engine.CollisionProfile])
#define ECC_FlatDynamic       ECC_GameTraceChannel1
#define ECC_FlatStatic        ECC_GameTraceChannel2
#define ECC_Sosed             ECC_GameTraceChannel3
#define ECC_ViewHuman         ECC_GameTraceChannel4
#define ECC_FlatObject        ECC_GameTraceChannel5
#define ECC_Action            ECC_GameTraceChannel6
#define ECC_FlatObjectReserve ECC_GameTraceChannel7

class AHuman;
class ASosed;
class AFlatObject;
class ATrapper;
class APathManager;
class AEventMgr;
class AMusic;

// Global functions of the original module
namespace HN
{
	// Plays Sound at Source and, unless bNoAlert, passes the noise to the Neighbor's current behavior when he is within
	// hearing range of Source: Silent 250, Medium 500, Loud 1000, Danger everywhere (MakeNoise, 0x12B6D0)
	void MakeNoise(UObject* WorldContextObject, USoundBase* Sound, ESoundCategory::Type Category, bool bNoAlert, AActor* Source);

	// The same for a place: the sound plays at SoundLocation, the Neighbor hears it at NoiseLocation (MakeNoiseAtLocation,
	// 0x12B530; the original also inlines it in many places)
	void MakeNoiseAtLocation(UObject* WorldContextObject, USoundBase* Sound, ESoundCategory::Type Category, bool bNoAlert,
		const FVector& SoundLocation, const FVector& NoiseLocation);

	// The player / trap placer / path grid (FindHuman 0x1185C0, FindTrapper 0x118F00, FindPathManager 0x11A790).
	// ASosed::FindSosed is the Neighbor's counterpart.
	AHuman* FindHuman();
	ATrapper* FindTrapper();
	APathManager* FindPathManager();
	AEventMgr* FindEventMgr();                                     // FUN_140118460
	// The first initialized music actor (FUN_140118680)
	AMusic* FindMusic();

	// The world the gameplay HUD began play in (DAT_141FE0088, set by AGameplayHUD::BeginPlay)
	extern TWeakObjectPtr<UWorld> HudWorld;

	// Screen size: the editor viewport in Play-In-Editor, else the game resolution; the HUD's world tells which
	// (FUN_14012F770 / FUN_14012F7E0)
	float GetScreenWidth();
	float GetScreenHeight();

	// Closest object with the tag (2D distance) that is not held or carried (FindNearestFlatObjectWithTag, 0x118750)
	AFlatObject* FindNearestFlatObjectWithTag(const FString& Tag, const FVector& Location);

	// Location of the room marker (AMarker) with the tag: kitchen, hall, lobby, tvroom... (FindRoomLocation, 0x118C60)
	FVector FindRoomLocation(const FString& Tag);

	// Is Point closer than MaxDistance to Eye, not blocked on the ViewHuman channel (Target ignored) and inside the view
	// cone around Direction, AngleWidth/AngleHeight being the full angles in radians (IsPointVisibleFromEye, 0x112EA0)
	bool IsPointVisibleFromEye(AActor* Target, const FVector& Point, const FVector& Eye, const FVector& Direction,
		float MaxDistance, float AngleWidth, float AngleHeight);

	// Can an object be seen from Eye: its bounds center or the place it was last seen at (placement 1) is closer than
	// MaxDistance, not blocked on the ViewHuman channel by anything but the object and inside the view cone; removed
	// objects are never seen (FUN_1401126C0)
	bool IsObjectVisibleFromEye(AFlatObject* Object, const FVector& Eye, const FVector& Direction, float MaxDistance,
		float AngleWidth, float AngleHeight);

	// How visible the player is from Eye: 0 while hidden under a bed or in a cupboard, otherwise 0.16 for each of six
	// points on his capsule that is visible (GetVisibilityFromEye, 0x1133C0)
	float GetVisibilityFromEye(AHuman* Target, const FVector& Eye, const FVector& Direction, float MaxDistance,
		float AngleWidth, float AngleHeight);

	// Sets up the level for round Round (0..4) from the actor tags roundN_door_freeze, _door_partially_open, _door_open,
	// _window_crash, _window_board, _switcher_on, _switcher_off, _delete, _exists, _visible, _non_visible and
	// _collision (ApplyRoundTags, 0x12BBA0)
	void ApplyRoundTags(int32 Round);

	// The original's random number in [0, Max] with its quirks: it draws an integer part with rand() and a fraction
	// rand() / 32767 (RandomFloat, 0x12D440)
	float RandomFloat(float Max);

	FORCEINLINE float Dist2D(const FVector& A, const FVector& B)
	{
		return FMath::Sqrt((A.X - B.X) * (A.X - B.X) + (A.Y - B.Y) * (A.Y - B.Y));
	}

	// The original finds the player, the Neighbor and the level helpers by iterating over every object of the class and
	// keeping the last one. In the editor the editor's own copy of the level exists next to the Play-In-Editor world, so
	// only objects of game worlds are taken here; a packaged game has one world and gets the original's result.
	template<class T>
	T* FindLastInGameWorld()
	{
		T* Found = nullptr;
		for (TObjectIterator<T> It; It; ++It)
		{
			UWorld* World = It->GetWorld();
			if (World && World->IsGameWorld())
			{
				Found = *It;
			}
		}
		return Found;
	}
}
