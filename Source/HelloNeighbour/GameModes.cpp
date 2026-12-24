// Game modes and the HUD - port of the decompiled code (RVAs of HelloNeighbour-Win64-Shipping.exe)

#include "HelloNeighbour.h"
#include "GameModes.h"
#include "FlatObject.h"
#include "Characters.h"
#include "Sosed.h"
#include "GameActors.h"

// Debug map: top left corner (DAT_141FE00C8, set in AGameplayHUD::BeginPlay) and size (DAT_141FA5178)
static FVector2D MapPosition(0.f, 0.f);
static const FVector2D MapSize(150.f, 150.f);

// ============================================================================================ FHudElement

FHudElement::FHudElement()
	: Position(FVector2D::ZeroVector)
	, Scale(1.f, 1.f)
	, Parent(nullptr)
	, FixedMin(FVector2D::ZeroVector)
	, FixedMax(FVector2D::ZeroVector)
	, Rotation(0.f)
	, bFixedBounds(false)
	, bVisible(true)
	, bEnabled(true)
{
}

// FUN_1401094E0
FHudElement::~FHudElement()
{
	for (int32 i = 0; i < Children.Num(); i++)
	{
		if (Children[i])
		{
			delete Children[i];
		}
	}
}

// 0x125150
FVector2D FHudElement::GetMin() const
{
	return FVector2D(MAX_FLT, MAX_FLT);
}

// 0x1250C0
FVector2D FHudElement::GetMax() const
{
	return FVector2D(-MAX_FLT, -MAX_FLT);
}

// FUN_14010B600
void FHudElement::AddChild(FHudElement* Child)
{
	Child->Parent = this;
	Children.Add(Child);
}

// FUN_14011A140
float FHudElement::GetRight() const
{
	if (bFixedBounds)
	{
		return FixedMax.X * Scale.X;
	}
	float Right = GetMax().X;
	for (int32 i = 0; i < Children.Num(); i++)
	{
		if (Right < Children[i]->GetRight() + Children[i]->Position.X)
		{
			Right = Children[i]->Position.X + Children[i]->GetRight();
		}
	}
	return Right * Scale.X;
}

// FUN_14011A200
float FHudElement::GetBottom() const
{
	if (bFixedBounds)
	{
		return FixedMax.Y * Scale.Y;
	}
	float Bottom = GetMax().Y;
	for (int32 i = 0; i < Children.Num(); i++)
	{
		if (Bottom < Children[i]->GetBottom() + Children[i]->Position.Y)
		{
			Bottom = Children[i]->Position.Y + Children[i]->GetBottom();
		}
	}
	return Bottom * Scale.Y;
}

// FUN_14011A2C0
float FHudElement::GetLeft() const
{
	if (bFixedBounds)
	{
		return FixedMin.X * Scale.X;
	}
	float Left = GetMin().X;
	for (int32 i = 0; i < Children.Num(); i++)
	{
		if (Children[i]->GetLeft() + Children[i]->Position.X < Left)
		{
			Left = Children[i]->Position.X + Children[i]->GetLeft();
		}
	}
	return Left * Scale.X;
}

// FUN_14011A380
float FHudElement::GetTop() const
{
	if (bFixedBounds)
	{
		return FixedMin.Y * Scale.Y;
	}
	float Top = GetMin().Y;
	for (int32 i = 0; i < Children.Num(); i++)
	{
		if (Children[i]->GetTop() + Children[i]->Position.Y < Top)
		{
			Top = Children[i]->Position.Y + Children[i]->GetTop();
		}
	}
	return Top * Scale.Y;
}

// FUN_140119060
float FHudElement::GetScreenX() const
{
	if (!Parent)
	{
		return Position.X;
	}
	const float ParentX = Parent->GetScreenX();
	return Position.X * Parent->Scale.X + ParentX;
}

// FUN_1401190A0
float FHudElement::GetScreenY() const
{
	if (!Parent)
	{
		return Position.Y;
	}
	const float ParentY = Parent->GetScreenY();
	return Position.Y * Parent->Scale.Y + ParentY;
}

// FUN_1401190E0 (the scale of the topmost element counts twice, as in the original)
float FHudElement::GetScreenScaleX() const
{
	if (!Parent)
	{
		return Scale.X;
	}
	return Parent->GetScreenScaleX() * Parent->Scale.X;
}

// FUN_140119110
float FHudElement::GetScreenScaleY() const
{
	if (!Parent)
	{
		return Scale.Y;
	}
	return Parent->GetScreenScaleY() * Parent->Scale.Y;
}

// FUN_140116BD0
void FHudElement::DrawTree(AHUD* HUD)
{
	if (!bVisible)
	{
		return;
	}
	Draw(HUD);
	for (int32 i = 0; i < Children.Num(); i++)
	{
		Children[i]->DrawTree(HUD);
	}
	DrawPost(HUD);
}

// FUN_140144BA0
void FHudElement::TickTree(float DeltaTime)
{
	if (!bEnabled)
	{
		return;
	}
	Tick(DeltaTime);
	for (int32 i = Children.Num() - 1; i >= 0; i--)
	{
		Children[i]->TickTree(DeltaTime);
	}
	TickPost(DeltaTime);
}

// ============================================================================================ FHudImage

FHudImage::FHudImage()
	: Texture(nullptr)
{
}

// 0x125170
FVector2D FHudImage::GetMin() const
{
	return FVector2D::ZeroVector;
}

// 0x1250E0
FVector2D FHudImage::GetMax() const
{
	if (Texture)
	{
		return FVector2D(Texture->GetSurfaceWidth(), Texture->GetSurfaceHeight());
	}
	return FVector2D::ZeroVector;
}

// 0x1244E0: the texture at its screen position, size (truncated to whole pixels) and rotation
void FHudImage::Draw(AHUD* HUD)
{
	const FLinearColor Tint(FColor::White);
	const FVector2D RotPivot(0.5f, 0.5f);
	float ScaleY;
	float ScaleX;
	float Y;
	float X;
	if (Parent)
	{
		ScaleY = Parent->GetScreenScaleY() * Parent->Scale.Y;
		ScaleX = Parent->GetScreenScaleX() * Parent->Scale.X;
		Y = Parent->GetScreenY() + Parent->Scale.Y * Position.Y;
		X = Parent->GetScreenX() + Parent->Scale.X * Position.X;
	}
	else
	{
		ScaleY = Scale.Y;
		ScaleX = Scale.X;
		Y = Position.Y;
		X = Position.X;
	}
	const FVector2D Max = GetMax();
	const FVector2D Min = GetMin();
	const float Height = (float)(int32)(Max.Y - Min.Y) * ScaleY;
	const float Width = (float)(int32)(Max.X - Min.X) * ScaleX;
	HUD->DrawTexture(Texture, (float)(int32)X, (float)(int32)Y, Width, Height, 0.f, 0.f, 1.f, 1.f, Tint, BLEND_Translucent, 1.f, false,
		Rotation, RotPivot);
}

// ============================================================================================ FHudInventory

// FUN_140107940: background with the slots 40 pixels inside its edges (top, left, right, bottom) and an icon in each
FHudInventory::FHudInventory()
	: InventoryComponent(nullptr)
	, Background(nullptr)
	, Direction(-1)
	, State(0)
{
	Background = new FHudImage();
	AddChild(Background);
	Background->Texture = Cast<UTexture2D>(LoadObject<UTexture>(nullptr, TEXT("Texture'/Game/gui/inventory.inventory'")));
	if (Background->Texture)
	{
		// (keeps the texture loaded like the other GUI textures, which the constructor helpers root; the packaged game
		// never collects objects loaded during startup)
		Background->Texture->AddToRoot();
	}
	for (int32 i = 0; i < 4; i++)
	{
		Slots[i] = new FHudElement();
		if (i == 0)
		{
			const float CenterX = Background->GetRight() + Background->GetLeft();
			Slots[0]->Position.Y = Background->GetTop() + 40.f;
			Slots[0]->Position.X = CenterX * 0.5f;
		}
		else if (i == 1)
		{
			const float Bottom = Background->GetBottom();
			const float Top = Background->GetTop();
			Slots[1]->Position.X = Background->GetLeft() + 40.f;
			Slots[1]->Position.Y = (Bottom + Top) * 0.5f;
		}
		else if (i == 2)
		{
			const float Bottom = Background->GetBottom();
			const float Top = Background->GetTop();
			Slots[2]->Position.X = Background->GetRight() - 40.f;
			Slots[2]->Position.Y = (Bottom + Top) * 0.5f;
		}
		else
		{
			const float CenterX = Background->GetRight() + Background->GetLeft();
			Slots[3]->Position.Y = Background->GetBottom() - 40.f;
			Slots[3]->Position.X = CenterX * 0.5f;
		}
		Background->AddChild(Slots[i]);
	}
	for (int32 i = 0; i < 4; i++)
	{
		Icons[i] = new FHudImage();
		Slots[i]->AddChild(Icons[i]);
	}
	Direction = -1;
	State = 0;
}

// FUN_14010A9D0
FHudInventory::~FHudInventory()
{
}

void FHudInventory::SetIcon(int32 Index)
{
	AFlatObject* Object = InventoryComponent->Items[Index];
	if (!Object)
	{
		Icons[Index]->Texture = nullptr;
		return;
	}
	Icons[Index]->Texture = Object->FlatComponent->itemIcon;
	FHudImage* Icon = Icons[Index];
	const float Top = Icon->GetTop();
	const float Left = Icon->GetLeft();
	const float Bottom = Icon->GetBottom();
	const float Right = Icon->GetRight();
	Icon->Position = FVector2D(-((Right + Left) * 0.5f), -((Bottom + Top) * 0.5f));
}

// FUN_140131C80
void FHudInventory::Open()
{
	if (bVisible)
	{
		return;
	}
	Icons[0]->Texture = nullptr;
	Icons[1]->Texture = nullptr;
	Icons[2]->Texture = nullptr;
	Icons[3]->Texture = nullptr;
	Items.SetNum(FMath::Min(InventoryComponent->Items.Num(), 4));
	for (int32 i = 0; i < Items.Num(); i++)
	{
		Items[i] = InventoryComponent->Items[i];
		SetIcon(i);
	}
	State = 0;
	Direction = -1;
	for (int32 i = 0; i < 4; i++)
	{
		Slots[i]->Scale = FVector2D(1.f, 1.f);
	}
	bVisible = true;
	bEnabled = true;
}

// (inlined in the original)
void FHudInventory::Close()
{
	if (bVisible)
	{
		State = 0;
		Direction = -1;
		bVisible = false;
		bEnabled = false;
	}
}

// 0x128120: grows the picked slot to 1.2 and keeps the icons in step with the inventory
void FHudInventory::TickPost(float DeltaTime)
{
	if (State == 1)
	{
		FHudElement* Slot = Slots[Direction];
		if (DeltaTime * 2.f < FMath::Abs(1.2f - Slot->Scale.X))
		{
			Slot->Scale.X = Slot->Scale.X + DeltaTime * 2.f;
			Slots[Direction]->Scale.Y = Slots[Direction]->Scale.X;
		}
		else
		{
			Slot->Scale.X = 1.2f;
			Slot->Scale.Y = 1.2f;
			State = 2;
		}
	}
	const int32 InventoryNum = InventoryComponent->Items.Num();
	if (Items.Num() == InventoryNum)
	{
		if (Items.Num() < 1)
		{
			return;
		}
		bool bSame = true;
		for (int32 i = 0; i < Items.Num(); i++)
		{
			if (Items[i] != InventoryComponent->Items[i])
			{
				bSame = false;
				break;
			}
		}
		if (bSame)
		{
			return;
		}
	}
	Items.SetNum(FMath::Min(InventoryNum, 4));
	for (int32 i = 0; i < Items.Num(); i++)
	{
		Items[i] = InventoryComponent->Items[i];
		SetIcon(i);
	}
}

// ============================================================================================ AGameplayHUD

// FUN_1400FCFC0
AGameplayHUD::AGameplayHUD(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	Screen = new FHudScreen();
	Screen->World = GetWorld();
	Cross = new FHudImage();
	{
		ConstructorHelpers::FObjectFinder<UTexture2D> Texture(TEXT("/Game/Gui/cross.cross"));
		Cross->Texture = Texture.Object;
	}
	SosedMarker = new FHudImage();
	{
		ConstructorHelpers::FObjectFinder<UTexture2D> Texture(TEXT("/Game/red_bar.red_bar"));
		SosedMarker->Texture = Texture.Object;
	}
	HumanMarker = new FHudImage();
	{
		ConstructorHelpers::FObjectFinder<UTexture2D> Texture(TEXT("/Game/green_bar.green_bar"));
		HumanMarker->Texture = Texture.Object;
	}
	Inventory = new FHudInventory();
	Inventory->Close();
	Human = nullptr;
	Sosed = nullptr;
	bShowGui = true;
	bDebugMap = false;
	ProgressValue = -1.f;
}

// 0x131040
void AGameplayHUD::SetShowGui(bool showGui)
{
	bShowGui = showGui;
}

// FUN_14010C7B0
void AGameplayHUD::BeginDestroy()
{
	Super::BeginDestroy();
	if (Cross)
	{
		delete Cross;
		Cross = nullptr;
	}
	if (Screen)
	{
		for (int32 i = 0; i < Screen->Elements.Num(); i++)
		{
			if (Screen->Elements[i])
			{
				delete Screen->Elements[i];
			}
		}
		delete Screen;
		Screen = nullptr;
	}
	if (Inventory)
	{
		delete Inventory;
		Inventory = nullptr;
	}
	if (SosedMarker)
	{
		delete SosedMarker;
		SosedMarker = nullptr;
	}
	if (HumanMarker)
	{
		delete HumanMarker;
		HumanMarker = nullptr;
	}
}

// FUN_14010D510: crosshair in the middle, inventory at the bottom left, debug map at the top right
void AGameplayHUD::BeginPlay()
{
	Super::BeginPlay();
	HN::HudWorld = GetWorld();
	const float CrossTop = Cross->GetTop();
	const float CrossLeft = Cross->GetLeft();
	const float CrossBottom = Cross->GetBottom();
	const float CrossRight = Cross->GetRight();
	const float ScreenHeight = HN::GetScreenHeight();
	const float ScreenWidth = HN::GetScreenWidth();
	Cross->Position = FVector2D(ScreenWidth * 0.5f - (CrossRight + CrossLeft) * 0.5f, ScreenHeight * 0.5f - (CrossBottom + CrossTop) * 0.5f);
	const float Height = HN::GetScreenHeight();
	const float InventoryBottom = Inventory->GetBottom();
	const float InventoryLeft = Inventory->GetLeft();
	Inventory->Position.X = 15.f - InventoryLeft;
	Inventory->Position.Y = (Height - 15.f) - InventoryBottom;
	HN::GetScreenHeight();
	const float Width = HN::GetScreenWidth();
	MapPosition = FVector2D((Width - MapSize.X) - 10.f, 10.f);
}

// FUN_140114460
void AGameplayHUD::ClampToMap(FHudElement* Element)
{
	const float X = Element->Position.X;
	if (MapPosition.X <= X)
	{
		if ((MapSize.X + MapPosition.X) - (Element->GetRight() - Element->GetLeft()) < X)
		{
			Element->Position.X = (MapSize.X + MapPosition.X) - (Element->GetRight() - Element->GetLeft());
		}
	}
	else
	{
		Element->Position.X = MapPosition.X;
	}
	const float Y = Element->Position.Y;
	if (Y < MapPosition.Y)
	{
		Element->Position.Y = MapPosition.Y;
		return;
	}
	if ((MapSize.Y + MapPosition.Y) - (Element->GetBottom() - Element->GetTop()) < Y)
	{
		Element->Position.Y = (MapSize.Y + MapPosition.Y) - (Element->GetBottom() - Element->GetTop());
	}
}

// FUN_140135980: ticks the GUI; on the debug map the markers show where the Neighbor (red) and the player (green) are,
// 1 pixel per 50 units around the map center
void AGameplayHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Cross->TickTree(DeltaSeconds);
	Inventory->TickTree(DeltaSeconds);
	SosedMarker->TickTree(DeltaSeconds);
	HumanMarker->TickTree(DeltaSeconds);
	if (!bDebugMap)
	{
		return;
	}
	if (!Sosed || !Human)
	{
		bDebugMap = true;
		if (!Human)
		{
			Human = HN::FindHuman();
		}
		if (!Sosed)
		{
			Sosed = ASosed::FindSosed();
		}
	}
	if (!Sosed || !Human)
	{
		return;
	}
	const FVector SosedLocation = Sosed->GetActorLocation();
	const FVector HumanLocation = Human->GetActorLocation();
	SosedMarker->Position.Y = MapSize.Y * 0.5f + MapPosition.Y + SosedLocation.Y * 0.02f;
	SosedMarker->Position.X = (MapSize.X * 0.5f + MapPosition.X) + SosedLocation.X * 0.02f;
	ClampToMap(SosedMarker);
	SosedMarker->Rotation = Sosed->GetActorRotation().Yaw + 90.f;
	HumanMarker->Position.Y = MapSize.Y * 0.5f + MapPosition.Y + HumanLocation.Y * 0.02f;
	HumanMarker->Position.X = (MapSize.X * 0.5f + MapPosition.X) + HumanLocation.X * 0.02f;
	ClampToMap(HumanMarker);
	HumanMarker->Rotation = Human->GetActorRotation().Yaw - 90.f;
}

// FUN_140116C40
void AGameplayHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!bShowGui)
	{
		return;
	}
	Cross->DrawTree(this);
	Inventory->DrawTree(this);
	if (bDebugMap && Sosed && Human)
	{
		DrawRect(FLinearColor(FColor(0, 0, 0, 128)), MapPosition.X, MapPosition.Y, MapSize.X, MapSize.Y);
		SosedMarker->DrawTree(this);
		HumanMarker->DrawTree(this);
	}
	if (0.f <= ProgressValue)
	{
		DrawRect(FLinearColor(FColor(0, 128, 0, 128)), 10.f, 10.f, 200.f, 20.f);
		DrawRect(FLinearColor(FColor(0, 255, 0, 128)), 10.f, 10.f, FMath::Min(ProgressValue, 1.f) * 200.f, 20.f);
	}
}

// ============================================================================================ AModeGameplay

// FUN_1400FDB70: the lighting presets
AModeGameplay::AModeGameplay(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	defaultSoundAttenuation = NewObject<USoundAttenuation>();
	Human = nullptr;
	Phase = 0;
	LightingIndex = 0;
	// 0 night
	{
		FLighting& L = Lightings[0];
		L.sunRotation = FVector(167.f, -18.f, -27.f);
		L.sunIntensity = 0.8f;
		L.sunColor = FColor(178, 199, 255, 255);
		L.sunTemperature = 8000.f;
		L.sunLightShaftBloom = false;
		L.skyLightIntensity = 2.f;
		L.skyLightColor = FColor(52, 17, 80, 255);
		L.skySphereBySunPosition = false;
		L.skySphereSunBrightness = 5.f;
		L.skySphereCloudSpeed = 3.f;
		L.skySphereCloudOpacity = 0.5f;
		L.skySphereStarsBrightness = 0.5f;
		L.skySphereSunHeight = -1.f;
		L.skySphereHorizonFalloff = 20.f;
		L.skySphereZenitColor = FLinearColor(0.f, 0.005f, 0.015f, 1.f);
		L.skySphereHorizonColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		L.skySphereCloudColor = FLinearColor(0.9f, 0.9f, 1.f, 1.f);
		L.skySphereOverallColor = FLinearColor(1.f, 1.f, 1.f, 1.f);
		L.fogSunMultiplier = 1.f;
		L.fogFogMultiplier = 1.f;
		L.fogDensityMultiplier = 1.f;
		L.fogDensityOffset = 0.f;
		L.fogDistanceScale = 1.f;
		L.fogAltitudeScale = 1.f;
		L.fogDistanceOffset = 0.f;
		L.fogGroundOffset = -100000.f;
		L.fogStartDistance = 15000.f;
		L.fogSunDiscScale = 1.f;
		L.fogDefaultBrightness = 50.f;
		L.fogDefaultLightColor = FColor(255, 191, 193, 255);
		L.windStrength = 0.075221f;
		L.windSpeed = 0.231565f;
	}
	// 1 morning
	{
		FLighting& L = Lightings[1];
		L.sunRotation = FVector(130.f, -12.f, -158.f);
		L.sunIntensity = 5.f;
		L.sunColor = FColor(255, 187, 217, 255);
		L.sunTemperature = 3906.f;
		L.sunLightShaftBloom = true;
		L.skyLightIntensity = 7.f;
		L.skyLightColor = FColor(80, 67, 80, 255);
		L.skySphereBySunPosition = false;
		L.skySphereSunBrightness = 22.f;
		L.skySphereCloudSpeed = 1.f;
		L.skySphereCloudOpacity = 1.4f;
		L.skySphereStarsBrightness = 0.1f;
		L.skySphereSunHeight = 0.13f;
		L.skySphereHorizonFalloff = 3.5f;
		L.skySphereZenitColor = FLinearColor(0.16f, 0.2f, 0.295f, 1.f);
		L.skySphereHorizonColor = FLinearColor(0.3f, 0.819f, 1.1f, 1.f);
		L.skySphereCloudColor = FLinearColor(0.675f, 0.38f, 0.485f, 1.f);
		L.skySphereOverallColor = FLinearColor(1.f, 1.f, 1.f, 1.f);
		L.fogSunMultiplier = 8.f;
		L.fogFogMultiplier = 9.f;
		L.fogDensityMultiplier = 1.f;
		L.fogDensityOffset = 0.f;
		L.fogDistanceScale = 2.81f;
		L.fogAltitudeScale = 1.661f;
		L.fogDistanceOffset = 0.742f;
		L.fogGroundOffset = -939330.f;
		L.fogStartDistance = 1967.f;
		L.fogSunDiscScale = 2.25f;
		L.fogDefaultBrightness = 1.64f;
		L.fogDefaultLightColor = FColor(255, 191, 193, 255);
		L.windStrength = 0.075221f;
		L.windSpeed = 0.231565f;
	}
	// 2 day
	{
		FLighting& L = Lightings[2];
		L.sunRotation = FVector(149.f, -59.f, -98.f);
		L.sunIntensity = 20.f;
		L.sunColor = FColor(207, 226, 255, 255);
		L.sunTemperature = 3857.f;
		L.sunLightShaftBloom = false;
		L.skyLightIntensity = 5.f;
		L.skyLightColor = FColor(107, 47, 37, 255);
		L.skySphereBySunPosition = false;
		L.skySphereSunBrightness = 11.f;
		L.skySphereCloudSpeed = 2.f;
		L.skySphereCloudOpacity = 1.4f;
		L.skySphereStarsBrightness = 0.1f;
		L.skySphereSunHeight = 0.65f;
		L.skySphereHorizonFalloff = 3.5f;
		L.skySphereZenitColor = FLinearColor(0.034f, 0.109f, 0.295f, 1.f);
		L.skySphereHorizonColor = FLinearColor(1.98f, 2.59f, 3.f, 1.f);
		L.skySphereCloudColor = FLinearColor(0.855f, 0.919f, 1.f, 1.f);
		L.skySphereOverallColor = FLinearColor(1.f, 1.f, 1.f, 1.f);
		L.fogSunMultiplier = 0.605f;
		L.fogFogMultiplier = 0.5f;
		L.fogDensityMultiplier = 1.f;
		L.fogDensityOffset = -1.f;
		L.fogDistanceScale = 38.f;
		L.fogAltitudeScale = 0.94f;
		L.fogDistanceOffset = -69535.5f;
		L.fogGroundOffset = -100000.f;
		L.fogStartDistance = 939.8f;
		L.fogSunDiscScale = 1.f;
		L.fogDefaultBrightness = 202.f;
		L.fogDefaultLightColor = FColor(33, 113, 162, 255);
		L.windStrength = 0.075221f;
		L.windSpeed = 0.231565f;
	}
	// 3 evening
	{
		FLighting& L = Lightings[3];
		L.sunRotation = FVector(168.f, -16.f, -71.f);
		L.sunIntensity = 5.5f;
		L.sunColor = FColor(255, 134, 87, 255);
		L.sunTemperature = 4403.f;
		L.sunLightShaftBloom = true;
		L.skyLightIntensity = 5.f;
		L.skyLightColor = FColor(15, 14, 71, 255);
		L.skySphereBySunPosition = false;
		L.skySphereSunBrightness = 65.f;
		L.skySphereCloudSpeed = 2.f;
		L.skySphereCloudOpacity = 1.f;
		L.skySphereStarsBrightness = 0.f;
		L.skySphereSunHeight = 0.18f;
		L.skySphereHorizonFalloff = 4.66f;
		L.skySphereZenitColor = FLinearColor(0.295f, 0.22f, 0.258f, 1.f);
		L.skySphereHorizonColor = FLinearColor(3.f, 0.83f, 0.f, 1.f);
		L.skySphereCloudColor = FLinearColor(0.855f, 0.919f, 1.f, 1.f);
		L.skySphereOverallColor = FLinearColor(1.f, 1.f, 1.f, 1.f);
		L.fogSunMultiplier = 0.3f;
		L.fogFogMultiplier = 1.5f;
		L.fogDensityMultiplier = 1.f;
		L.fogDensityOffset = 0.f;
		L.fogDistanceScale = 1.f;
		L.fogAltitudeScale = 0.94f;
		L.fogDistanceOffset = 9.5f;
		L.fogGroundOffset = 100000.f;
		L.fogStartDistance = 700.f;
		L.fogSunDiscScale = 1.f;
		L.fogDefaultBrightness = 25.f;
		L.fogDefaultLightColor = FColor(255, 85, 0, 255);
		L.windStrength = 0.075221f;
		L.windSpeed = 0.231565f;
	}
	// 4 dream
	{
		FLighting& L = Lightings[4];
		L.sunRotation = FVector(143.5f, -42.f, -74.f);
		L.sunIntensity = 9.f;
		L.sunColor = FColor(255, 195, 81, 255);
		L.sunTemperature = 4403.f;
		L.sunLightShaftBloom = true;
		L.skyLightIntensity = 3.f;
		L.skyLightColor = FColor(76, 0, 5, 255);
		L.skySphereBySunPosition = false;
		L.skySphereSunBrightness = 50.f;
		L.skySphereCloudSpeed = 18.f;
		L.skySphereCloudOpacity = 5.f;
		L.skySphereStarsBrightness = 0.f;
		L.skySphereSunHeight = 0.47f;
		L.skySphereHorizonFalloff = 3.f;
		L.skySphereZenitColor = FLinearColor(0.191f, 0.232f, 0.295f, 1.f);
		L.skySphereHorizonColor = FLinearColor(1.98f, 2.58f, 3.f, 1.f);
		L.skySphereCloudColor = FLinearColor(0.215f, 0.203f, 0.151f, 1.f);
		L.skySphereOverallColor = FLinearColor(1.f, 1.f, 1.f, 1.f);
		L.fogSunMultiplier = 0.46f;
		L.fogFogMultiplier = 16.9f;
		L.fogDensityMultiplier = 0.001f;
		L.fogDensityOffset = 0.f;
		L.fogDistanceScale = 1.f;
		L.fogAltitudeScale = 1.f;
		L.fogDistanceOffset = 57.5f;
		L.fogGroundOffset = -100000.f;
		L.fogStartDistance = 1968.f;
		L.fogSunDiscScale = 1.f;
		L.fogDefaultBrightness = -17.f;
		L.fogDefaultLightColor = FColor(195, 241, 255, 255);
		L.windStrength = 0.075221f;
		L.windSpeed = 0.231565f;
	}
}

// FUN_14010DA20: random seed from the time of day, day 0 with the night preset
void AModeGameplay::BeginPlay()
{
	Super::BeginPlay();
	FMath::RandInit((int32)((double)(FDateTime::Now().GetTicks() % ETimespan::TicksPerDay) * 1e-07));
	Human = HN::FindHuman();
	Phase = 0;
	LightingIndex = 0;
	SetLighting(Lightings[0]);
}

// FUN_140138800: the next day starts when the player has been caught
void AModeGameplay::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Human && Human->CaughtState == 3)
	{
		NextPhase();
	}
}

// EndSession (exec thunk calls NextPhase)
void AModeGameplay::EndSession()
{
	NextPhase();
}

// 0x119DE0
FLighting AModeGameplay::GetLighting()
{
	return Lightings[LightingIndex];
}

// 0x119E80
int32 AModeGameplay::GetLightingIndex()
{
	return LightingIndex;
}

// FUN_14010BCB0
void AModeGameplay::SetLighting(const FLighting& Lighting)
{
	for (TObjectIterator<ADirectionalLight> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		It->SetActorRotation(FRotator(Lighting.sunRotation.Y, Lighting.sunRotation.Z, Lighting.sunRotation.X));
		It->GetLightComponent()->SetIntensity(Lighting.sunIntensity);
		It->GetLightComponent()->SetLightColor(FLinearColor(Lighting.sunColor));
		It->GetLightComponent()->SetTemperature(Lighting.sunTemperature);
		It->GetLightComponent()->SetEnableLightShaftBloom(Lighting.sunLightShaftBloom);
	}
	for (TObjectIterator<ASkyLight> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		It->GetLightComponent()->SetIntensity(Lighting.skyLightIntensity);
		It->GetLightComponent()->SetLightColor(FLinearColor(Lighting.skyLightColor));
	}
	for (TObjectIterator<AAtmosphericFog> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		UAtmosphericFogComponent* Fog = It->GetAtmosphericFogComponent();
		Fog->SetSunMultiplier(Lighting.fogSunMultiplier);
		Fog->SetFogMultiplier(Lighting.fogFogMultiplier);
		Fog->SetDensityMultiplier(Lighting.fogDensityMultiplier);
		Fog->SetDensityOffset(Lighting.fogDensityOffset);
		Fog->SetDistanceScale(Lighting.fogDistanceScale);
		Fog->SetAltitudeScale(Lighting.fogAltitudeScale);
		Fog->SetDistanceOffset(Lighting.fogDistanceOffset);
		Fog->GroundOffset = Lighting.fogGroundOffset;
		Fog->SetStartDistance(Lighting.fogStartDistance);
		Fog->SunDiscScale = Lighting.fogSunDiscScale;
		Fog->SetDefaultBrightness(Lighting.fogDefaultBrightness);
		Fog->SetDefaultLightColor(FLinearColor(Lighting.fogDefaultLightColor));
	}
	for (TObjectIterator<AWindDirectionalSource> It; It; ++It)
	{
		if (!It->IsActorInitialized())
		{
			continue;
		}
		It->GetComponent()->Strength = Lighting.windStrength;
		It->GetComponent()->Speed = Lighting.windSpeed;
	}
}

// 0x117A40
void AModeGameplay::NextPhase()
{
	Phase++;
	int32 Index;
	do
	{
		Index = FMath::Rand() % 4;
	}
	while (Index == LightingIndex);
	LightingIndex = Index;
	SetLighting(Lightings[Index]);
	ASosed* Sosed = ASosed::FindSosed();
	if (Sosed)
	{
		Sosed->RestartScript();
	}
	if (Human)
	{
		Human->ResetForNextPhase();
	}
	APlayerStart* PlayerStart = nullptr;
	for (TObjectIterator<APlayerStart> It; It; ++It)
	{
		if (It->IsActorInitialized())
		{
			PlayerStart = *It;
			break;
		}
	}
	// doors close and go back to their placement
	for (TObjectIterator<AFlatDoor> It; It; ++It)
	{
		AFlatDoor* Door = *It;
		if (!Door->IsActorInitialized())
		{
			continue;
		}
		for (int32 i = 0; i < (Door->doorPart2.staticMeshComponent->StaticMesh != nullptr) + 1; i++)
		{
			Door->SetPartClosed(i);
		}
		Door->RestorePlacement(0, false);
	}
	HN::FindTrapper();
	// objects far from the player start go back to their placement (unless someone holds them); the trapper's traps
	// are removed
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		AFlatObject* Object = *It;
		if (!Object->IsActorInitialized() || Object->IsA(AFlatDoor::StaticClass()))
		{
			continue;
		}
		if (!Object->bPlacedByTrapper)
		{
			const FVector StartLocation = PlayerStart->GetActorLocation();
			const FVector Location = Object->GetActorLocation();
			if (1000.f < HN::Dist2D(Location, StartLocation) && 3 < (uint8)(Object->mode - 3))
			{
				Object->RestorePlacement(0, true);
			}
		}
		else
		{
			Object->RemoveObject();
		}
	}
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->ActorHasTag(TEXT("target_restore")))
		{
			It->RestorePlacement(0, true);
		}
	}
	// broken windows are repaired (the counter check is not limited to initialized windows in the original either)
	for (TObjectIterator<AFlatWindow> It; It; ++It)
	{
		AFlatWindow* Window = *It;
		if (Window->IsActorInitialized() && Window->bCrashed)
		{
			Window->RepairCounter++;
		}
		if (0 <= Window->RepairCounter)
		{
			Window->bCrashed = false;
			Window->glassMeshComponent->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Window->glassMeshComponent->SetVisibility(true, false);
			Window->FlatComponent->MarkPathDirty();
		}
	}
	HN::FindTrapper()->PlaceTraps();
	if (Sosed)
	{
		Sosed->RestartScript();
	}
}

// FUN_14012F440
void AModeGameplay::SaveLevelState(const FString& Path)
{
	TArray<uint8> Data;
	FMemoryWriter Writer(Data);
	int32 Count = 0;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->IsA(AFlatObject::StaticClass()))
		{
			Count++;
		}
	}
	Writer << Count;
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->IsA(AFlatObject::StaticClass()))
		{
			FString ClassName = It->GetClass()->GetFName().ToString();
			Writer << ClassName;
			It->SaveState(Writer);
		}
	}
	GEngine->AddOnScreenDebugMessage(-1, 1.f, FColor::Green, Path);
	FFileHelper::SaveArrayToFile(Data, *Path);
}

// FUN_140120620: the objects of the level are replaced by the saved ones
void AModeGameplay::LoadLevelState(const FString& Path)
{
	for (TObjectIterator<AFlatObject> It; It; ++It)
	{
		if (It->IsActorInitialized() && It->IsA(AFlatObject::StaticClass()))
		{
			It->Destroy(false, true);
		}
	}
	GetWorld()->ForceGarbageCollection(true);
	TArray<uint8> Data;
	FFileHelper::LoadFileToArray(Data, *Path, 0);
	FMemoryReader Reader(Data, true);
	int32 Count = 0;
	Reader << Count;
	for (int32 i = 0; i < Count; i++)
	{
		FString ClassName;
		Reader << ClassName;
		UClass* Class = nullptr;
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (It->GetFName().ToString() == ClassName)
			{
				Class = *It;
				break;
			}
		}
		AFlatObject* Object = Cast<AFlatObject>(GetWorld()->SpawnActor(Class, nullptr, nullptr, FActorSpawnParameters()));
		if (!Object)
		{
			// (the original would crash on a class that no longer exists; the rest of the file cannot be read then)
			break;
		}
		Object->LoadState(Reader);
	}
}

// ============================================================================================ AHelloNeighbourGameMode

AHelloNeighbourGameMode::AHelloNeighbourGameMode(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
}
