// Enums and structs of the HelloNeighbour module (names and members from the game's reflection data).

#pragma once

#include "HNTypes.generated.h"

class UStaticMeshComponent;

UENUM(BlueprintType)
namespace EFlatDoorType
{
	enum Type
	{
		FDT_Left,
		FDT_Right,
		FDT_Double,
	};
}

UENUM(BlueprintType)
namespace EFlatObjectMode
{
	enum Type
	{
		FOM_Free,           // physics on
		FOM_Fixed,          // standing still, no physics
		FOM_Suspend,        // waiting to be dropped (no physics until something moves it)
		FOM_HandleSosed,    // in the Neighbor's hand
		FOM_HandleHuman,    // in the player's hand
		FOM_Carry,          // being dragged by the player
		FOM_Inventory,      // in the player's inventory (hidden)
		FOM_Projectile,     // thrown
		FOM_Delete,         // removed from the game (hidden)
	};
}

UENUM(BlueprintType)
namespace EFlatObjectType
{
	enum Type
	{
		FOT_Small,          // fits in the inventory
		FOT_Medium,         // carried in the hand
		FOT_Large,          // dragged
		FOT_StaticBig,
		FOT_StaticSmall,
		FOT_Special,
	};
}

UENUM(BlueprintType)
namespace ENavAreaFlag
{
	enum Type
	{
		NAF_Default,
		NAF_Jump,
		NAF_Crouch,
		NAF_Window,
	};
}

UENUM(BlueprintType)
namespace ESosedMode
{
	enum Type
	{
		ESM_Script,
		ESM_Idle,
		ESM_Attack,
		ESM_Hunt,
	};
}

UENUM(BlueprintType)
namespace ESoundCategory
{
	enum Type
	{
		FSC_Silent,         // heard within 2.5 m
		FSC_Medium,         // 5 m
		FSC_Loud,           // 10 m
		FSC_Danger,         // everywhere
	};
}

// A place next to an object where a character stands to use it (relative location and yaw)
USTRUCT(BlueprintType)
struct FActionPoint
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = ActionPoint)
	FVector location;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = ActionPoint)
	float rotation;

	FActionPoint() : location(FVector::ZeroVector), rotation(0.f) {}
};

// One wing of a door
USTRUCT(BlueprintType)
struct FDoorPart
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	UStaticMeshComponent* staticMeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	bool bLeftSided;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	bool bMirror;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	bool bClosed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	float openAngle;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = DoorPart)
	FVector pathCenterPoint;

	// defaults from AFlatDoor's constructor: closed, opens by 120 degrees
	FDoorPart() : staticMeshComponent(nullptr), bLeftSided(true), bMirror(false), bClosed(true), openAngle(120.f), pathCenterPoint(FVector::ZeroVector) {}
};

// A cover of the exit door's keypad, removed with the matching key code
USTRUCT(BlueprintType)
struct FHiDoorCover
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = HiDoorCover)
	UStaticMeshComponent* staticMeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = HiDoorCover)
	FString keyCode;

	// FHiDoorCover::FHiDoorCover (FUN_140107E20)
	FHiDoorCover() : staticMeshComponent(nullptr), keyCode(TEXT("unknown")) {}
};

// One lighting preset of AModeGameplay (0 Night, 1 Morning, 2 Day, 3 Evening, 4 Dream). The sky sphere Blueprint
// (/Game/extras/sky_sphere) reads the reflected skySphere* values through AModeGameplay::GetLighting; the other members
// are applied by AModeGameplay::SetLighting to the level's DirectionalLight, SkyLight, AtmosphericFog and
// WindDirectionalSource. The native layout is the original's (0xB8 bytes, see AModeGameplay::AModeGameplay).
USTRUCT(BlueprintType)
struct FLighting
{
	GENERATED_USTRUCT_BODY()

	// ---- not reflected: DirectionalLight and SkyLight ----
	FVector sunRotation;               // (Roll, Pitch, Yaw), applied with FRotator::MakeFromEuler
	float sunIntensity;
	FColor sunColor;
	float sunTemperature;
	bool sunLightShaftBloom;
	float skyLightIntensity;
	FColor skyLightColor;

	// ---- reflected: sky sphere ----
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) bool skySphereBySunPosition;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereSunBrightness;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereCloudSpeed;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereCloudOpacity;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereStarsBrightness;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereSunHeight;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) float skySphereHorizonFalloff;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) FLinearColor skySphereZenitColor;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) FLinearColor skySphereHorizonColor;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) FLinearColor skySphereCloudColor;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = Lighting) FLinearColor skySphereOverallColor;

	// ---- not reflected: AtmosphericFog and WindDirectionalSource ----
	float fogSunMultiplier;
	float fogFogMultiplier;
	float fogDensityMultiplier;
	float fogDensityOffset;
	float fogDistanceScale;
	float fogAltitudeScale;
	float fogDistanceOffset;
	float fogGroundOffset;
	float fogStartDistance;
	float fogSunDiscScale;
	float fogDefaultBrightness;
	FColor fogDefaultLightColor;
	float windStrength;
	float windSpeed;

	// engine defaults
	FLighting()
		: sunRotation(0.f, -45.f, 0.f), sunIntensity(10.f), sunColor(FColor::White), sunTemperature(6500.f), sunLightShaftBloom(false)
		, skyLightIntensity(1.f), skyLightColor(FColor::White)
		, skySphereBySunPosition(true), skySphereSunBrightness(50.f), skySphereCloudSpeed(1.f), skySphereCloudOpacity(0.7f)
		, skySphereStarsBrightness(0.1f), skySphereSunHeight(0.2f), skySphereHorizonFalloff(3.f)
		, skySphereZenitColor(FLinearColor::Black), skySphereHorizonColor(FLinearColor::Black), skySphereCloudColor(FLinearColor::Black)
		, skySphereOverallColor(FLinearColor::White)
		, fogSunMultiplier(1.f), fogFogMultiplier(1.f), fogDensityMultiplier(1.f), fogDensityOffset(0.f), fogDistanceScale(1.f)
		, fogAltitudeScale(1.f), fogDistanceOffset(0.f), fogGroundOffset(-100000.f), fogStartDistance(15000.f), fogSunDiscScale(1.f)
		, fogDefaultBrightness(50.f), fogDefaultLightColor(FColor::White), windStrength(0.1f), windSpeed(0.1f)
	{}
};

// One part of a stand (drawer or door of a cupboard/fridge/nightstand): slides by locationDelta or turns by rotationDelta
USTRUCT(BlueprintType)
struct FStandPart
{
	GENERATED_USTRUCT_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = StandPart)
	UStaticMeshComponent* staticMeshComponent;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = StandPart)
	bool bClosed;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = StandPart)
	FVector locationDelta;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = StandPart)
	float rotationDelta;

	FStandPart() : staticMeshComponent(nullptr), bClosed(true), locationDelta(FVector::ZeroVector), rotationDelta(0.f) {}
};
