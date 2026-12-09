#include "View/PaperUnitActor.h"

#include "Engine/Texture2D.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"

namespace
{
	// 拆图脚本给每张图四周留的透明边（Tools/Art/extract_char_art.py 的 PAD）
	const double ArtPad = 16.0;
	const int32 SwayRows = 8; // 图片竖着切几段，摆动才是弯的而不是整张斜

	// 下面都是表现手感，不是规则数值
	const float BreatheSpeed = 2.4f;
	const float BreatheAmount = 0.025f;
	const float SwaySpeed = 2.2f;
	const double SwayAmount = 0.035;   // 占图高
	const float HopsPerSecond = 3.f;
	const double HopHeight = 0.12;     // 占图高
	const float AttackSeconds = 0.32f;
	const double AttackReach = 0.3;    // 占图高
	const float HitSeconds = 0.35f;
	const double HitShake = 0.04;      // 占图高
	const float MergeSeconds = 0.35f;
	const float MergePop = 0.3f;
	const float BlinkSeconds = 0.13f;
	const float BlinkMin = 2.5f;
	const float BlinkMax = 5.5f;
	const double EliteOutlinePixels = 8.0;
	const FLinearColor EliteColor(1.f, 0.78f, 0.2f, 1.f);
	const FLinearColor ShadowColor(0.f, 0.f, 0.f, 0.35f);

	// 点选手感（2026-11-19 试玩反馈：点猫难点中）。先按图框找，再按放大一圈的范围找；
	// 两只猫放大后的范围重叠时，重叠那块只认各自原来的范围（图框和脚下格子）。
	const double PickExpandX = 0.15;   // 左右各放大图宽的几成
	const double PickExpandY = 0.1;    // 上下各放大图高的几成
	const double PickCellExpand = 0.2; // 脚下格子四边各放大格宽的几成
}

double APaperUnitActor::GetPickCellExpand()
{
	return PickCellExpand;
}

FBox2D APaperUnitActor::GetPickRect(const APlayerController* Controller, bool bExpanded) const
{
	FBox2D Box(ForceInit);
	if (!Controller || SpriteHalfW <= 0.0)
	{
		return Box;
	}
	const double PadX = bExpanded ? SpriteHalfW * 2.0 * PickExpandX : 0.0;
	const double PadY = bExpanded ? (SpriteTop - SpriteBottom) * PickExpandY : 0.0;
	const FTransform& Transform = Sprite->GetComponentTransform();
	const FVector Corners[4] = {
		FVector(-SpriteHalfW - PadX, 0.0, SpriteBottom - PadY),
		FVector(SpriteHalfW + PadX, 0.0, SpriteBottom - PadY),
		FVector(-SpriteHalfW - PadX, 0.0, SpriteTop + PadY),
		FVector(SpriteHalfW + PadX, 0.0, SpriteTop + PadY)
	};
	for (const FVector& Corner : Corners)
	{
		FVector2D Screen;
		if (Controller->ProjectWorldLocationToScreen(Transform.TransformPosition(Corner), Screen, true))
		{
			Box += Screen;
		}
	}
	return Box;
}

APaperUnitActor::APaperUnitActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 图片画在本地 XZ 平面：X 是相机右方，Z 是相机上方；原点在脚底
	Sprite = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Sprite"));
	Sprite->SetupAttachment(Root);
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->CastShadow = false;

	// 影子平铺在地面上，不跟着整个单位朝向相机
	Shadow = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Shadow"));
	Shadow->SetupAttachment(Root);
	Shadow->SetUsingAbsoluteRotation(true);
	Shadow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Shadow->CastShadow = false;
}

void APaperUnitActor::Setup(const FUnitArtSet& InArt, UMaterialInterface* UnitMaterial, UMaterialInterface* ShadowMaterial, UTexture2D* ShadowTexture, int32 Seed, int32 ShadowPriority)
{
	Random.Initialize(Seed);
	Phase = Random.FRandRange(0.f, 2.f * PI);
	NextBlink = Random.FRandRange(BlinkMin, BlinkMax);
	LastLocation = GetActorLocation();

	SpriteMaterial = UMaterialInstanceDynamic::Create(UnitMaterial, this);
	Sprite->SetMaterial(0, SpriteMaterial);
	ShadowMaterialInstance = UMaterialInstanceDynamic::Create(ShadowMaterial, this);
	ShadowMaterialInstance->SetTextureParameterValue(TEXT("Tex"), ShadowTexture);
	ShadowMaterialInstance->SetVectorParameterValue(TEXT("Tint"), ShadowColor);
	Shadow->SetMaterial(0, ShadowMaterialInstance);
	Shadow->SetTranslucentSortPriority(ShadowPriority);

	Art = FUnitArtSet();
	SetArt(InArt);
	RebuildShadow();
}

void APaperUnitActor::SetArt(const FUnitArtSet& InArt)
{
	if (InArt.Normal == Art.Normal && InArt.Hit == Art.Hit && InArt.Blink == Art.Blink)
	{
		return;
	}
	Art = InArt;
	ShownTexture = nullptr;
	RebuildSprite();
}

void APaperUnitActor::SetSize(double NewHeight, double NewShadowWidth, double ShadowDepthScale)
{
	const double NewDepth = NewShadowWidth * ShadowDepthScale;
	if (FMath::IsNearlyEqual(NewHeight, Height) && FMath::IsNearlyEqual(NewShadowWidth, ShadowWidth) && FMath::IsNearlyEqual(NewDepth, ShadowDepth))
	{
		return;
	}
	Height = NewHeight;
	ShadowWidth = NewShadowWidth;
	ShadowDepth = NewDepth;
	RebuildSprite();
	RebuildShadow();
}

void APaperUnitActor::SetElite(bool bNewElite)
{
	if (bNewElite == bElite)
	{
		return;
	}
	bElite = bNewElite;
	RebuildSprite();
}

void APaperUnitActor::SetSortPriority(int32 Priority)
{
	Sprite->SetTranslucentSortPriority(Priority);
}

void APaperUnitActor::RebuildSprite()
{
	if (!Art.Normal || !SpriteMaterial)
	{
		return;
	}
	const double TexW = FMath::Max(1, Art.Normal->GetSizeX());
	const double TexH = FMath::Max(1, Art.Normal->GetSizeY());
	const double PerPixel = Height / FMath::Max(1.0, TexH - ArtPad * 2.0);
	const double HalfW = TexW * PerPixel * 0.5;
	const double Top = (TexH - ArtPad) * PerPixel;
	SpriteHalfW = HalfW;
	SpriteTop = Top;
	SpriteBottom = Top - TexH * PerPixel;

	TArray<FVector> Vertices;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	for (int32 Row = 0; Row <= SwayRows; ++Row)
	{
		const double V = (double)Row / SwayRows;
		const double Z = Top - V * TexH * PerPixel;
		Vertices.Add(FVector(-HalfW, 0.0, Z));
		Vertices.Add(FVector(HalfW, 0.0, Z));
		UVs.Add(FVector2D(0.0, V));
		UVs.Add(FVector2D(1.0, V));
		if (Row < SwayRows)
		{
			const int32 A = Row * 2;
			Triangles.Append({ A, A + 1, A + 2, A + 2, A + 1, A + 3 });
		}
	}
	Sprite->CreateMeshSection_LinearColor(0, Vertices, Triangles, TArray<FVector>(), UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	Sprite->SetMaterial(0, SpriteMaterial);

	const double Outline = bElite ? EliteOutlinePixels : 0.0;
	SpriteMaterial->SetVectorParameterValue(TEXT("Outline"), bElite ? EliteColor : FLinearColor(0.f, 0.f, 0.f, 0.f));
	SpriteMaterial->SetVectorParameterValue(TEXT("OutlineUV"), FLinearColor(Outline / TexW, Outline / TexH, 0.f, 0.f));
	SpriteMaterial->SetScalarParameterValue(TEXT("SwaySpeed"), SwaySpeed);
}

void APaperUnitActor::RebuildShadow()
{
	const double HalfW = ShadowWidth * 0.5;
	const double HalfD = ShadowDepth * 0.5;
	const TArray<FVector> Vertices = { FVector(HalfD, -HalfW, 0.5), FVector(HalfD, HalfW, 0.5), FVector(-HalfD, -HalfW, 0.5), FVector(-HalfD, HalfW, 0.5) };
	const TArray<int32> Triangles = { 0, 1, 2, 2, 1, 3 };
	const TArray<FVector2D> UVs = { FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1) };
	Shadow->CreateMeshSection_LinearColor(0, Vertices, Triangles, TArray<FVector>(), UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);
	if (ShadowMaterialInstance)
	{
		Shadow->SetMaterial(0, ShadowMaterialInstance);
	}
}

void APaperUnitActor::PlayAttack(const FVector& TowardWorld)
{
	FVector Dir = TowardWorld - GetActorLocation();
	Dir.Z = 0.0;
	AttackDir = Dir.GetSafeNormal();
	AttackAge = 0.f;
}

void APaperUnitActor::PlayHit()
{
	HitAge = 0.f;
}

void APaperUnitActor::PlayMerge()
{
	MergeAge = 0.f;
}

void APaperUnitActor::PlayDie(float Seconds)
{
	DieSeconds = FMath::Max(0.05f, Seconds);
	DieAge = 0.f;
}

FVector APaperUnitActor::GetHeadWorld() const
{
	return GetActorLocation() + GetActorUpVector() * Height;
}

UTexture2D* APaperUnitActor::CurrentTexture() const
{
	if (HitAge >= 0.f && Art.Hit)
	{
		return Art.Hit;
	}
	if (BlinkLeft > 0.f && Art.Blink)
	{
		return Art.Blink;
	}
	return Art.Normal;
}

void APaperUnitActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!SpriteMaterial || !Art.Normal)
	{
		return;
	}
	Age += DeltaSeconds;

	// 走路：位置在变就一蹦一蹦，停下来慢慢收住
	const FVector Location = GetActorLocation();
	const bool bMoving = FVector::DistSquared(Location, LastLocation) > FMath::Square(0.05);
	LastLocation = Location;
	HopAmount = FMath::FInterpTo(HopAmount, bMoving ? 1.f : 0.f, DeltaSeconds, 12.f);
	if (HopAmount > 0.01f)
	{
		HopPhase += DeltaSeconds * PI * HopsPerSecond;
	}
	else
	{
		HopPhase = 0.f;
	}
	const double Hop = FMath::Abs(FMath::Sin(HopPhase)) * HopHeight * Height * HopAmount;

	// 呼吸：竖着伸缩，横着反过来一点点
	const float Breathe = FMath::Sin(Age * BreatheSpeed + Phase) * BreatheAmount;
	FVector Scale(1.0 - Breathe * 0.6, 1.0, 1.0 + Breathe);
	FVector Offset(0.0, 0.0, Hop);
	float Flash = 0.f;
	float Alpha = 1.f;

	if (AttackAge >= 0.f)
	{
		AttackAge += DeltaSeconds;
		const float T = AttackAge / AttackSeconds;
		if (T >= 1.f)
		{
			AttackAge = -1.f;
		}
		else
		{
			const FVector Local = GetActorTransform().InverseTransformVectorNoScale(AttackDir);
			Offset += Local * (FMath::Sin(PI * T) * AttackReach * Height);
		}
	}
	if (HitAge >= 0.f)
	{
		HitAge += DeltaSeconds;
		const float T = HitAge / HitSeconds;
		if (T >= 1.f)
		{
			HitAge = -1.f;
		}
		else
		{
			Flash = FMath::Max(Flash, 0.8f * (1.f - T));
			Offset.X += FMath::Sin(HitAge * 70.f) * HitShake * Height * (1.f - T);
		}
	}
	if (MergeAge >= 0.f)
	{
		MergeAge += DeltaSeconds;
		const float T = MergeAge / MergeSeconds;
		if (T >= 1.f)
		{
			MergeAge = -1.f;
		}
		else
		{
			Scale *= 1.0 + MergePop * FMath::Sin(PI * T);
			Flash = FMath::Max(Flash, 0.6f * (1.f - T));
		}
	}
	if (DieAge >= 0.f)
	{
		DieAge += DeltaSeconds;
		const float T = FMath::Min(1.f, DieAge / DieSeconds);
		Scale *= 1.0 - 0.6 * T;
		Alpha = 1.f - T;
		Flash = FMath::Max(Flash, 0.5f * (1.f - T));
	}

	// 眨眼
	NextBlink -= DeltaSeconds;
	BlinkLeft = FMath::Max(0.f, BlinkLeft - DeltaSeconds);
	if (NextBlink <= 0.f)
	{
		BlinkLeft = BlinkSeconds;
		NextBlink = Random.FRandRange(BlinkMin, BlinkMax);
	}

	Sprite->SetRelativeLocation(Offset);
	Sprite->SetRelativeScale3D(Scale);
	Shadow->SetRelativeScale3D(FVector(1.0 - 0.3 * Hop / FMath::Max(1.0, HopHeight * Height)) * (1.0 - (1.0 - Alpha) * 0.5));

	UTexture2D* Wanted = CurrentTexture();
	if (Wanted != ShownTexture)
	{
		ShownTexture = Wanted;
		SpriteMaterial->SetTextureParameterValue(TEXT("Tex"), Wanted);
	}
	SpriteMaterial->SetScalarParameterValue(TEXT("Flash"), Flash);
	SpriteMaterial->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.f, 1.f, 1.f, Alpha));
	const FVector SwayAxis = GetActorForwardVector() * (SwayAmount * Height);
	SpriteMaterial->SetVectorParameterValue(TEXT("Sway"), FLinearColor(SwayAxis.X, SwayAxis.Y, SwayAxis.Z, Phase));
	ShadowMaterialInstance->SetVectorParameterValue(TEXT("Tint"), FLinearColor(ShadowColor.R, ShadowColor.G, ShadowColor.B, ShadowColor.A * Alpha));
}
