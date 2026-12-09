#include "View/BattleView.h"

#include "Battle.h"
#include "Battle/BattleSubsystem.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "TextureCompiler.h"
#include "View/PaperUnitActor.h"

namespace
{
	// 高亮颜色，照 demo。只是表现，不是规则数值。
	const FLinearColor MoveColor(0.12f, 0.32f, 0.02f, 0.45f);
	const FLinearColor MergeColor(0.65f, 0.09f, 0.21f, 0.45f);
	const FLinearColor AttackColor(0.76f, 0.07f, 0.07f, 0.5f);
	const FLinearColor CardColor(1.0f, 0.58f, 0.04f, 0.4f);
	const FLinearColor SelectColor(1.0f, 0.34f, 0.02f, 0.6f);
	const FLinearColor ReadyColor(1.0f, 0.75f, 0.1f, 0.3f);
	const FLinearColor TideColor(0.06f, 0.38f, 0.91f, 0.5f);

	// 排序：贴地的最底下，站着的按离相机的远近排，贴相机的最上面。
	const int32 FloorPriorityBase = -30000;
	const int32 HighlightPriority = -29000;
	const int32 StandPriorityOrigin = 20000;
	const int32 HudPriorityBase = 30000;
	const double HudDepth = 1000.0;
	const int32 FloorWarpSteps = 16; // 反投影到地面的层要细分，否则贴图沿对角线错开

	int32 DepthPriority(double Depth)
	{
		return FMath::Clamp(StandPriorityOrigin - FMath::RoundToInt32(Depth), -StandPriorityOrigin, StandPriorityOrigin);
	}

	const float MoveSpeedCells = 6.f;    // 每秒几格，只是表现
	const float DeathSeconds = 0.7f;
	const float MergeSeconds = 0.25f;
	const float FloaterSeconds = 1.5f;
	// 单位图高占一格宽的几倍；影子宽占一格宽的几倍、纵深是宽的几成。只是表现
	const double UnitHeightLv1 = 0.95;
	const double UnitHeightPerLevel = 0.17;
	const double HeroHeight = 1.05;
	const double BossHeight = 1.8;
	const double ShadowWidthCells = 0.7;
	const double ShadowDepthRatio = 0.45;
	const int32 ShadowPriority = HighlightPriority + 500; // 在高亮之上、所有站着的东西之下

	double UnitHeightCells(const FUnit& Unit)
	{
		if (Unit.bBoss)
		{
			return BossHeight;
		}
		if (Unit.Element == EElement::Hero)
		{
			return HeroHeight;
		}
		return UnitHeightLv1 + UnitHeightPerLevel * (FMath::Clamp(Unit.Level, 1, 3) - 1);
	}

	const TCHAR* ElementArtName(EElement Element)
	{
		switch (Element)
		{
		case EElement::Fire: return TEXT("fire");
		case EElement::Wind: return TEXT("wind");
		default: return TEXT("water");
		}
	}

	const TCHAR* TerrainGroup(ETerrain Terrain)
	{
		switch (Terrain)
		{
		case ETerrain::Water: return TEXT("water");
		case ETerrain::Lava: return TEXT("lava");
		case ETerrain::High: return TEXT("high");
		case ETerrain::Grass: return TEXT("grass");
		case ETerrain::Rift: return TEXT("rift");
		default: return TEXT("");
		}
	}

	UTexture2D* LoadArtTexture(FName Id)
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/Level/T_%s.T_%s"), *Id.ToString(), *Id.ToString());
		return LoadObject<UTexture2D>(nullptr, *Path);
	}
}

ABattleView::ABattleView()
{
	PrimaryActorTick.bCanEverTick = true;
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	SetRootComponent(Camera);
	Camera->bConstrainAspectRatio = true;
	Camera->AspectRatio = 16.f / 9.f;

	// 让贴图颜色接近原图：不要泛光、暗角、自动曝光和电影色调曲线。
	FPostProcessSettings& Post = Camera->PostProcessSettings;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = 0.f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.f;
	Post.bOverride_AutoExposureMethod = true;
	Post.AutoExposureMethod = AEM_Manual;
	Post.bOverride_AutoExposureBias = true;
	Post.AutoExposureBias = 0.f;
	Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	Post.AutoExposureApplyPhysicalCameraExposure = false;
	Post.bOverride_ToneCurveAmount = true;
	Post.ToneCurveAmount = 0.f;
	Post.bOverride_BlueCorrection = true;
	Post.BlueCorrection = 0.f;
	Post.bOverride_ExpandGamut = true;
	Post.ExpandGamut = 0.f;
	Post.bOverride_LocalExposureMethod = true;
	Post.LocalExposureMethod = ELocalExposureMethod::Bilateral;
	Post.bOverride_LocalExposureHighlightContrastScale = true;
	Post.LocalExposureHighlightContrastScale = 1.f;
	Post.bOverride_LocalExposureShadowContrastScale = true;
	Post.LocalExposureShadowContrastScale = 1.f;
}

void ABattleView::BeginPlay()
{
	Super::BeginPlay();

	FString Error;
	bArtLoaded = Art.Load(Error);
	if (!bArtLoaded)
	{
		UE_LOG(LogCat, Error, TEXT("场景数据读取失败：%s"), *Error);
		return;
	}
	LayerMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Level/M_Layer.M_Layer"));
	UnitMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Units/M_Unit.M_Unit"));
	ShadowTexture = LoadUnitTexture(TEXT("Shadow"));

	SetActorLocation(Art.CameraPos);
	SetActorRotation(FRotator(-Art.PitchDegrees, 0.0, 0.0));
	Camera->SetFieldOfView((float)Art.FovDegrees);

	if (APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0))
	{
		Controller->SetViewTarget(this);
	}

	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		StartedHandle = Subsystem->OnBattleStarted.AddUObject(this, &ABattleView::OnBattleStarted);
		if (Subsystem->GetBattle())
		{
			OnBattleStarted();
		}
	}
}

void ABattleView::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->OnBattleStarted.Remove(StartedHandle);
	}
	Super::EndPlay(Reason);
}

UBattleSubsystem* ABattleView::GetSubsystem() const
{
	UGameInstance* Instance = GetGameInstance();
	return Instance ? Instance->GetSubsystem<UBattleSubsystem>() : nullptr;
}

FBattle* ABattleView::GetBattle() const
{
	UBattleSubsystem* Subsystem = GetSubsystem();
	return Subsystem ? Subsystem->GetBattle() : nullptr;
}

void ABattleView::OnBattleStarted()
{
	FBattle* Battle = GetBattle();
	if (!Battle || !bArtLoaded)
	{
		return;
	}
	for (auto& Pair : UnitActors)
	{
		if (Pair.Value)
		{
			Pair.Value->Destroy();
		}
	}
	UnitActors.Reset();
	for (auto& Pair : DyingActors)
	{
		if (Pair.Key)
		{
			Pair.Key->Destroy();
		}
	}
	DyingActors.Reset();
	Floaters.Reset();
	NextEvent = 0;
	ClearSelection();
	ShownTerrain.Reset();
	bShownTide = false;
	IntroAge = 0.f;

	const FName BoardName(*FString::Printf(TEXT("%dx%d"), Battle->GetLevel().Cols, Battle->GetLevel().Rows));
	if (const FArtBoard* Found = Art.Boards.Find(BoardName))
	{
		Board = *Found;
	}
	else
	{
		UE_LOG(LogCat, Error, TEXT("没有棋盘贴图 %s"), *BoardName.ToString());
	}
	RebuildScene();
}

bool ABattleView::GetGuidePoint(FVector2D& OutCanvas, bool& bOutUi) const
{
	bOutUi = false;
	FBattle* Battle = GetBattle();
	if (!Battle || !Battle->GetState().bEnemyPaused)
	{
		return false;
	}
	const FBattleState& State = Battle->GetState();
	const FLevelConfig& Level = Battle->GetLevel();
	const int32 Full = Battle->GetRules().AtbFull;
	const auto CellPoint = [this](FCell Cell) { return Art.FlatToScreen(CellCenterFlat(Cell)); };

	// 选中的猫已满条时指目标，否则指要选的猫
	const FUnit* Selected = Select == EBattleSelect::Unit ? Battle->FindUnit(SelectedUnit) : nullptr;
	const bool bSelectedReady = Selected && Selected->Atb >= Full;
	switch (Level.GuideAction)
	{
	case EGuideAction::Attack:
		if (bSelectedReady)
		{
			const TArray<FAttackTarget> Targets = Battle->GetAttackTargets(*Selected);
			if (Targets.Num() > 0)
			{
				OutCanvas = CellPoint(Targets[0].Cell);
				return true;
			}
		}
		for (const FUnit& Unit : State.Units)
		{
			if (Unit.Side == ESide::Player)
			{
				OutCanvas = CellPoint(Unit.Cell());
				return true;
			}
		}
		return false;
	case EGuideAction::Move:
	{
		if (bSelectedReady)
		{
			FCell Best;
			int32 BestCol = -1;
			for (const FMoveOption& Option : Battle->GetMovable(*Selected))
			{
				if (!Option.bMerge && Option.Cell.Col > BestCol)
				{
					BestCol = Option.Cell.Col;
					Best = Option.Cell;
				}
			}
			if (BestCol >= 0)
			{
				OutCanvas = CellPoint(Best);
				return true;
			}
		}
		// 指离敌方大本营最近的猫，优先已满条的
		const FUnit* Pick = nullptr;
		for (const FUnit& Unit : State.Units)
		{
			if (Unit.Side != ESide::Player)
			{
				continue;
			}
			const bool bReady = Unit.Atb >= Full;
			const bool bPickReady = Pick && Pick->Atb >= Full;
			if (!Pick || (bReady && !bPickReady) || (bReady == bPickReady && Unit.Col > Pick->Col))
			{
				Pick = &Unit;
			}
		}
		if (Pick)
		{
			OutCanvas = CellPoint(Pick->Cell());
			return true;
		}
		return false;
	}
	case EGuideAction::Merge:
		if (bSelectedReady)
		{
			for (const FMoveOption& Option : Battle->GetMovable(*Selected))
			{
				if (Option.bMerge)
				{
					OutCanvas = CellPoint(Option.Cell);
					return true;
				}
			}
		}
		for (const FUnit& Unit : State.Units)
		{
			if (Unit.Side == ESide::Player && Unit.Atb >= Full && Battle->GetMovable(Unit).ContainsByPredicate([](const FMoveOption& Option) { return Option.bMerge; }))
			{
				OutCanvas = CellPoint(Unit.Cell());
				return true;
			}
		}
		return false;
	case EGuideAction::Deploy:
		if (Select == EBattleSelect::Belt)
		{
			const TArray<FCell> Spots = Battle->GetDeploySpots(ESide::Player);
			if (Spots.Num() > 0)
			{
				OutCanvas = CellPoint(Spots.Last());
				return true;
			}
			return false;
		}
		if (State.PlayerBelt.Num() > 0)
		{
			OutCanvas = FVector2D(CatLayout::BeltX + CatLayout::BeltW * 0.5, CatLayout::BeltY + CatLayout::BeltH * 0.5);
			bOutUi = true;
			return true;
		}
		return false;
	case EGuideAction::Card:
		if (Select == EBattleSelect::Card)
		{
			const FCell Middle{ Level.Cols / 2, Level.BaseRow - 1 };
			OutCanvas = CellPoint(Middle);
			return true;
		}
		if (const FArtLayer* Layer = Art.FindLayer(TEXT("BtnRift")))
		{
			OutCanvas = Layer->Pos + Layer->Size * 0.5;
			bOutUi = true;
			return true;
		}
		return false;
	default:
		return false;
	}
}

void ABattleView::ClearQuads(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads)
{
	for (UProceduralMeshComponent* Quad : Quads)
	{
		if (Quad)
		{
			Quad->DestroyComponent();
		}
	}
	Quads.Reset();
}

UProceduralMeshComponent* ABattleView::AddQuad(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const FVector Corners[4], UTexture* Texture, const FLinearColor& Tint, int32 Priority, bool bAttached)
{
	// 角的顺序：左上、右上、左下、右下
	const TArray<FVector> Vertices = { Corners[0], Corners[1], Corners[2], Corners[3] };
	const TArray<int32> Triangles = { 0, 1, 2, 2, 1, 3 };
	const TArray<FVector2D> UVs = { FVector2D(0, 0), FVector2D(1, 0), FVector2D(0, 1), FVector2D(1, 1) };
	return AddMesh(Quads, Vertices, Triangles, UVs, Texture, Tint, Priority, bAttached);
}

UProceduralMeshComponent* ABattleView::AddMesh(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const TArray<FVector>& Vertices, const TArray<int32>& Triangles, const TArray<FVector2D>& UVs, UTexture* Texture, const FLinearColor& Tint, int32 Priority, bool bAttached)
{
	UProceduralMeshComponent* Quad = NewObject<UProceduralMeshComponent>(this);
	Quad->SetupAttachment(RootComponent);
	if (!bAttached)
	{
		Quad->SetAbsolute(true, true, true);
	}
	Quad->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Quad->CastShadow = false;
	Quad->RegisterComponent();

	Quad->CreateMeshSection_LinearColor(0, Vertices, Triangles, TArray<FVector>(), UVs, TArray<FLinearColor>(), TArray<FProcMeshTangent>(), false);

	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(LayerMaterial, this);
	if (Texture)
	{
		Material->SetTextureParameterValue(TEXT("Tex"), Texture);
	}
	Material->SetVectorParameterValue(TEXT("Tint"), Tint);
	Quad->SetMaterial(0, Material);
	Quad->SetTranslucentSortPriority(Priority);
	Quads.Add(Quad);
	return Quad;
}

UProceduralMeshComponent* ABattleView::AddFlatQuad(TArray<TObjectPtr<UProceduralMeshComponent>>& Quads, const FVector2D& Pos, const FVector2D& Size, UTexture* Texture, const FLinearColor& Tint, int32 Priority)
{
	const FVector Corners[4] = {
		Art.FlatToWorld(Pos),
		Art.FlatToWorld(FVector2D(Pos.X + Size.X, Pos.Y)),
		Art.FlatToWorld(FVector2D(Pos.X, Pos.Y + Size.Y)),
		Art.FlatToWorld(Pos + Size)
	};
	return AddQuad(Quads, Corners, Texture, Tint, Priority);
}

void ABattleView::AddFloorLayer(const FArtLayer& Layer, const FVector2D& Offset)
{
	const FVector2D Pos = Layer.Pos + Offset;
	TArray<FVector> Vertices;
	TArray<FVector2D> UVs;
	TArray<int32> Triangles;
	const int32 Steps = FloorWarpSteps;
	for (int32 Row = 0; Row <= Steps; ++Row)
	{
		for (int32 Col = 0; Col <= Steps; ++Col)
		{
			const FVector2D UV((double)Col / Steps, (double)Row / Steps);
			Vertices.Add(Art.GroundFromCanvas(Pos + Layer.Size * UV));
			UVs.Add(UV);
			if (Row < Steps && Col < Steps)
			{
				const int32 Corner = Row * (Steps + 1) + Col;
				Triangles.Append({ Corner, Corner + 1, Corner + Steps + 1, Corner + Steps + 1, Corner + 1, Corner + Steps + 2 });
			}
		}
	}
	AddMesh(SceneQuads, Vertices, Triangles, UVs, LoadArtTexture(Layer.Id), FLinearColor::White, FloorPriorityBase + Layer.Order, false);
}

void ABattleView::AddStandLayer(const FArtLayer& Layer, const FVector2D& Offset, TArray<FVector>* OutCorners)
{
	// 一张和相机平面平行的纸片，放在脚所在的深度，并按深度放大：默认相机看过去和画布上一模一样。
	const FVector2D Pos = Layer.Pos + Offset;
	const double Depth = Art.DepthOf(Art.GroundFromCanvas(FVector2D(Art.Center.X, Layer.FootY + Offset.Y)));
	const FVector Corners[4] = {
		Art.ScreenToWorld(Pos, Depth),
		Art.ScreenToWorld(FVector2D(Pos.X + Layer.Size.X, Pos.Y), Depth),
		Art.ScreenToWorld(FVector2D(Pos.X, Pos.Y + Layer.Size.Y), Depth),
		Art.ScreenToWorld(Pos + Layer.Size, Depth)
	};
	// 城堡的侧翼会盖住棋盘最边上几格。单位藏在后面就看不见了，所以城堡排在整个棋盘的后面，只保留位置上的视差。
	const bool bCastle = Layer.Group == TEXT("player_base") || Layer.Group == TEXT("enemy_base");
	const double SortDepth = bCastle ? FMath::Max(Depth, Art.DepthOf(Art.FlatToWorld(Board.Origin)) + 1.0) : Depth;
	if (OutCorners)
	{
		OutCorners->Append(Corners, 4);
	}
	AddQuad(SceneQuads, Corners, LoadArtTexture(Layer.Id), FLinearColor::White, DepthPriority(SortDepth) + Layer.Order);
}

void ABattleView::AddHudLayer(const FArtLayer& Layer)
{
	// 顶点相对相机摆，挂在相机上，相机怎么动都不错位。
	const FTransform Rest(FRotator(-Art.PitchDegrees, 0.0, 0.0), Art.CameraPos);
	const auto Local = [this, &Rest](const FVector2D& Canvas) { return Rest.InverseTransformPosition(Art.ScreenToWorld(Canvas, HudDepth)); };
	const FVector Corners[4] = {
		Local(Layer.Pos),
		Local(FVector2D(Layer.Pos.X + Layer.Size.X, Layer.Pos.Y)),
		Local(FVector2D(Layer.Pos.X, Layer.Pos.Y + Layer.Size.Y)),
		Local(Layer.Pos + Layer.Size)
	};
	AddQuad(SceneQuads, Corners, LoadArtTexture(Layer.Id), FLinearColor::White, HudPriorityBase + Layer.Order, true);
}

void ABattleView::AddStandingTile(const FArtLayer& Layer, const FVector2D& RectPos, const FVector2D& RectSize, double CellBottom)
{
	// 火苗、草叶、水花、石块：脚踩在格子前沿，立起来。画超出格子前沿的部分垂到地面以下。
	const FVector Foot = Art.FlatToWorld(FVector2D(RectPos.X + RectSize.X * 0.5, FMath::Min(RectPos.Y + RectSize.Y, CellBottom)));
	const double Below = FMath::Max(0.0, RectPos.Y + RectSize.Y - CellBottom) * Art.YScale;
	const double Height = RectSize.Y * Art.YScale;
	const FVector Right = Art.CameraRight() * (RectSize.X * 0.5);
	const FVector Up = Art.CameraUp();
	const FVector Corners[4] = {
		Foot - Right + Up * (Height - Below),
		Foot + Right + Up * (Height - Below),
		Foot - Right - Up * Below,
		Foot + Right - Up * Below
	};
	AddQuad(TerrainQuads, Corners, LoadArtTexture(Layer.Id), FLinearColor::White, DepthPriority(Art.DepthOf(Foot)) + Layer.Order % 8);
}

void ABattleView::RebuildScene()
{
	ClearQuads(SceneQuads);
	ClearQuads(TerrainQuads);
	ClearQuads(HighlightQuads);
	EnemyCastleCorners.Reset();

	FBattle* Battle = GetBattle();
	const FLevelConfig& Level = Battle->GetLevel();
	const bool bPlayerBase = Level.bHasPlayerBase;
	const bool bPlayerBelt = Level.PlayerBeltInterval > 0;
	const bool bEnemyBelt = Level.EnemyBeltInterval > 0;

	// 城堡就是大本营，要盖住凸出格：白色城堡的右下角卡凸出格的右下角，黑色城堡的左下角卡凸出格的左下角。炮台跟着城堡走。
	const double BaseBottom = Board.Origin.Y + (Level.BaseRow + 1) * Board.Cell.Y;
	const FVector2D PlayerCorner = Art.FlatToScreen(FVector2D(Board.Origin.X, BaseBottom));
	const FVector2D EnemyCorner = Art.FlatToScreen(FVector2D(Board.Origin.X + Level.Cols * Board.Cell.X, BaseBottom));
	const FVector2D PlayerOffset = PlayerCorner - Art.CatCastleCorner + Board.PlayerNudge;
	const FVector2D EnemyOffset = EnemyCorner - Art.EnemyCastleCorner + Board.EnemyNudge;

	// 城堡两档：敌方按大本营档位（弱用小的），我方开局用小的，升级后换大的
	const int32 PlayerTier = Battle->GetState().PlayerBaseLevel >= 2 ? 2 : 1;
	const int32 EnemyTier = Level.EnemyBase.Id == TEXT("weak") ? 1 : 2;
	ShownPlayerTier = PlayerTier;
	if (bPlayerBase)
	{
		AddCastle(TEXT("player"), PlayerTier, PlayerCorner + Board.PlayerNudge);
	}
	AddCastle(TEXT("enemy"), EnemyTier, EnemyCorner + Board.EnemyNudge);

	for (const FArtLayer& Layer : Art.Layers)
	{
		if (Layer.Kind == TEXT("grid") || Layer.Kind == TEXT("tile") || Layer.Kind == TEXT("ui"))
		{
			continue;
		}
		const FName Group = Layer.Group;
		if ((Group == TEXT("player_base") || Group == TEXT("player_cannon")) && !bPlayerBase)
		{
			continue;
		}
		if (Group == TEXT("player_belt") && !bPlayerBelt)
		{
			continue;
		}
		if (Group == TEXT("enemy_belt") && !bEnemyBelt)
		{
			continue;
		}
		// 城堡主体换成按档位的新图；旧投影只配大城堡
		if (Layer.Id == TEXT("CatCastle") || Layer.Id == TEXT("EnemyCastle"))
		{
			continue;
		}
		if ((Layer.Id == TEXT("CatCastleShadow") && PlayerTier != 2) || (Layer.Id == TEXT("EnemyCastleShadow") && EnemyTier != 2))
		{
			continue;
		}
		const bool bPlayerSide = Group == TEXT("player_base") || Group == TEXT("player_cannon");
		const bool bEnemySide = Group == TEXT("enemy_base") || Group == TEXT("enemy_cannon");
		const FVector2D Offset = bPlayerSide ? PlayerOffset : (bEnemySide ? EnemyOffset : FVector2D::ZeroVector);
		if (Layer.Kind == TEXT("floor"))
		{
			AddFloorLayer(Layer, Offset);
		}
		else if (Layer.Kind == TEXT("stand"))
		{
			AddStandLayer(Layer, Offset);
		}
		else if (Layer.Kind == TEXT("hud"))
		{
			AddHudLayer(Layer);
		}
	}

	if (const FArtLayer* GridLayer = Art.FindLayer(Board.Texture))
	{
		AddFlatQuad(SceneQuads, GridLayer->Pos, GridLayer->Size, LoadArtTexture(GridLayer->Id), FLinearColor::White, FloorPriorityBase + GridLayer->Order);
	}
}

void ABattleView::AddCastle(FName Side, int32 Tier, const FVector2D& Corner)
{
	const FCastleArt* Body = Art.Castles.FindByPredicate([Side, Tier](const FCastleArt& Castle) { return Castle.Side == Side && Castle.Tier == Tier && !Castle.bShadow; });
	if (!Body)
	{
		return;
	}
	const FArtLayer* Old = Art.FindLayer(Side == TEXT("player") ? TEXT("CatCastle") : TEXT("EnemyCastle"));
	const FArtLayer* OldShadow = Art.FindLayer(Side == TEXT("player") ? TEXT("CatCastleShadow") : TEXT("EnemyCastleShadow"));
	const FVector2D BodyPos = Corner - Body->Corner;
	for (const FCastleArt& Part : Art.Castles)
	{
		if (Part.Side != Side || Part.Tier != Tier)
		{
			continue;
		}
		FArtLayer Layer;
		Layer.Id = Part.Id;
		Layer.Group = Side == TEXT("player") ? TEXT("player_base") : TEXT("enemy_base");
		Layer.Pos = BodyPos + Part.Offset;
		Layer.Size = Part.Size;
		Layer.FootY = Corner.Y;
		if (Part.bShadow)
		{
			Layer.Order = OldShadow ? OldShadow->Order : 0;
			AddFloorLayer(Layer, FVector2D::ZeroVector);
		}
		else
		{
			Layer.Order = Old ? Old->Order : 0;
			AddStandLayer(Layer, FVector2D::ZeroVector, Side == TEXT("enemy") ? &EnemyCastleCorners : nullptr);
		}
	}
}

FVector2D ABattleView::CellCenterFlat(FCell Cell) const
{
	return Board.Origin + FVector2D((Cell.Col + 0.5) * Board.Cell.X, (Cell.Row + 0.5) * Board.Cell.Y);
}

FVector ABattleView::CellToWorld(FCell Cell) const
{
	return Art.FlatToWorld(CellCenterFlat(Cell));
}

FCell ABattleView::WorldToCell(const FVector& World) const
{
	const FVector2D Flat = Art.WorldToFlat(World) - Board.Origin;
	return FCell{ FMath::FloorToInt32(Flat.X / Board.Cell.X), FMath::FloorToInt32(Flat.Y / Board.Cell.Y) };
}

FVector ABattleView::BaseWorld(ESide Side) const
{
	FBattle* Battle = GetBattle();
	return Battle ? CellToWorld(Side == ESide::Player ? Battle->GetState().PlayerBaseCell : Battle->GetState().EnemyBaseCell) : FVector::ZeroVector;
}

int32 ABattleView::UnitPriority(const FVector& World) const
{
	return DepthPriority(Art.DepthOf(World));
}

APaperUnitActor* ABattleView::FindUnitActor(int32 UnitId) const
{
	const TObjectPtr<APaperUnitActor>* Found = UnitActors.Find(UnitId);
	return Found ? Found->Get() : nullptr;
}

UTexture2D* ABattleView::LoadUnitTexture(const FString& Name)
{
	if (const TObjectPtr<UTexture2D>* Found = UnitTextures.Find(Name))
	{
		return Found->Get();
	}
	const FString Path = FString::Printf(TEXT("/Game/Art/Units/T_%s.T_%s"), *Name, *Name);
	UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path);
	if (!Texture)
	{
		UE_LOG(LogCat, Warning, TEXT("单位贴图缺失：%s"), *Path);
	}
#if WITH_EDITOR
	// 编辑器里贴图是后台编译的，没编完时读到的是占位图的尺寸，单位会被拉得巨大
	else
	{
		UTexture* const Pending[] = { Texture };
		FTextureCompilingManager::Get().FinishCompilation(Pending);
	}
#endif
	UnitTextures.Add(Name, Texture);
	return Texture;
}

FUnitArtSet ABattleView::UnitArt(const FUnit& Unit)
{
	// 我方：Cat_元素_等级、主角 Hero；敌方：Monster_元素_等级，Boss 用同元素的 3 级怪放大
	FString Name;
	const int32 Level = FMath::Clamp(Unit.Level, 1, 3);
	if (Unit.Element == EElement::Hero)
	{
		Name = TEXT("Hero");
	}
	else if (Unit.Side == ESide::Player)
	{
		Name = FString::Printf(TEXT("Cat_%s_%d"), ElementArtName(Unit.Element), Level);
	}
	else
	{
		Name = FString::Printf(TEXT("Monster_%s_%d"), ElementArtName(Unit.Element), Unit.bBoss ? 3 : Level);
	}
	FUnitArtSet Set;
	Set.Normal = LoadUnitTexture(Name);
	Set.Hit = LoadUnitTexture(Name + TEXT("_Hit"));
	Set.Blink = LoadUnitTexture(Name + TEXT("_Blink"));
	return Set;
}

APaperUnitActor* ABattleView::SpawnUnit(const FUnit& Unit)
{
	const FRotator Facing = FRotationMatrix::MakeFromXZ(Art.CameraRight(), Art.CameraUp()).Rotator();
	const FTransform Transform(Facing, CellToWorld(Unit.Cell()));
	APaperUnitActor* Actor = GetWorld()->SpawnActorDeferred<APaperUnitActor>(APaperUnitActor::StaticClass(), Transform, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	Actor->FinishSpawning(Transform);
	Actor->Setup(UnitArt(Unit), UnitMaterial, LayerMaterial, ShadowTexture, Unit.Id, ShadowPriority);
	Actor->SetSortPriority(UnitPriority(Actor->GetActorLocation()));
	return Actor;
}

void ABattleView::SyncUnits(float DeltaSeconds)
{
	FBattle* Battle = GetBattle();
	const FBattleState& State = Battle->GetState();

	for (const FUnit& Unit : State.Units)
	{
		TObjectPtr<APaperUnitActor>* Found = UnitActors.Find(Unit.Id);
		APaperUnitActor* Actor = Found ? Found->Get() : nullptr;
		if (!Actor)
		{
			Actor = SpawnUnit(Unit);
			UnitActors.Add(Unit.Id, Actor);
		}
		// 合成升级后换图；大小按格宽算，棋盘越大格子越小
		Actor->SetArt(UnitArt(Unit));
		Actor->SetElite(Unit.bElite);
		Actor->SetSize(Board.Cell.X * UnitHeightCells(Unit), Board.Cell.X * ShadowWidthCells, ShadowDepthRatio);

		const FVector Target = CellToWorld(Unit.Cell());
		Actor->SetActorLocation(FMath::VInterpConstantTo(Actor->GetActorLocation(), Target, DeltaSeconds, MoveSpeedCells * (float)Board.Cell.X));
		Actor->SetSortPriority(UnitPriority(Actor->GetActorLocation()));
	}

	// 状态里没有了的单位：死亡和合成已经由事件转入 DyingActors，其余（撤回造成的）直接销毁。
	TArray<int32> Removed;
	for (const auto& Pair : UnitActors)
	{
		if (!Battle->FindUnit(Pair.Key))
		{
			Removed.Add(Pair.Key);
		}
	}
	for (int32 Id : Removed)
	{
		if (APaperUnitActor* Actor = UnitActors.FindRef(Id))
		{
			if (!DyingActors.Contains(Actor))
			{
				Actor->Destroy();
			}
		}
		UnitActors.Remove(Id);
	}

	for (auto It = DyingActors.CreateIterator(); It; ++It)
	{
		It.Value() -= DeltaSeconds;
		if (It.Value() <= 0.f)
		{
			if (It.Key())
			{
				It.Key()->Destroy();
			}
			It.RemoveCurrent();
		}
	}
}

void ABattleView::SyncTerrain()
{
	FBattle* Battle = GetBattle();
	const FBattleState& State = Battle->GetState();
	if (ShownTerrain == State.Terrain && bShownTide == State.bTideHigh)
	{
		return;
	}
	ShownTerrain = State.Terrain;
	bShownTide = State.bTideHigh;
	ClearQuads(TerrainQuads);

	const FVector2D Scale(Board.Cell.X / Art.TileCell.X, Board.Cell.Y / Art.TileCell.Y);
	for (int32 Row = 0; Row < State.Rows; ++Row)
	{
		for (int32 Col = 0; Col < State.Cols; ++Col)
		{
			const FCell Cell{ Col, Row };
			const ETerrain Terrain = Battle->TerrainAt(Cell);
			if (Terrain == ETerrain::None)
			{
				continue;
			}
			const FName Group(TerrainGroup(Terrain));
			const FVector2D CellPos = Board.Origin + FVector2D(Col * Board.Cell.X, Row * Board.Cell.Y);
			for (const FArtLayer& Layer : Art.Layers)
			{
				if (Layer.Kind != TEXT("tile") || Layer.Group != Group)
				{
					continue;
				}
				const FVector2D Local((Layer.Pos.X - Layer.CellX) * Scale.X, (Layer.Pos.Y - Art.TileCellY) * Scale.Y);
				const FVector2D Size = Layer.Size * Scale;
				// 名字以 Low 结尾的是平铺的地面。裂谷是地上的坑，全部贴地；其余（水花、草叶、火苗、石块）立起来。
				const bool bLow = Layer.Id.ToString().EndsWith(TEXT("Low"));
				if (bLow || Terrain == ETerrain::Rift)
				{
					AddFlatQuad(TerrainQuads, CellPos + Local, Size, LoadArtTexture(Layer.Id), FLinearColor::White, FloorPriorityBase + 100 + Layer.Order);
				}
				else
				{
					AddStandingTile(Layer, CellPos + Local, Size, CellPos.Y + Board.Cell.Y);
				}
			}
		}
	}
	if (State.bTideHigh)
	{
		for (const FCell& Cell : State.TideCells)
		{
			const FVector2D CellPos = Board.Origin + FVector2D(Cell.Col * Board.Cell.X, Cell.Row * Board.Cell.Y);
			AddFlatQuad(TerrainQuads, CellPos, Board.Cell, nullptr, TideColor, HighlightPriority - 1);
		}
	}
}

void ABattleView::SyncHighlights()
{
	ClearQuads(HighlightQuads);
	FBattle* Battle = GetBattle();
	const FBattleState& State = Battle->GetState();
	const auto Mark = [this](FCell Cell, const FLinearColor& Color)
	{
		const FVector2D CellPos = Board.Origin + FVector2D(Cell.Col * Board.Cell.X, Cell.Row * Board.Cell.Y);
		const FVector2D Inset = Board.Cell * 0.04;
		AddFlatQuad(HighlightQuads, CellPos + Inset, Board.Cell - Inset * 2.0, nullptr, Color, HighlightPriority);
	};

	if (State.Result != EBattleResult::Ongoing)
	{
		return;
	}
	const int32 Full = Battle->GetRules().AtbFull;
	if (IsBaseGuideOn())
	{
		for (const FCell& Cell : Battle->GetBaseAttackCells(ESide::Enemy))
		{
			Mark(Cell, AttackColor);
		}
	}
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side == ESide::Player && Unit.Atb >= Full)
		{
			Mark(Unit.Cell(), ReadyColor);
		}
	}
	switch (Select)
	{
	case EBattleSelect::Unit:
		if (const FUnit* Unit = Battle->FindUnit(SelectedUnit))
		{
			Mark(Unit->Cell(), SelectColor);
			if (Unit->Atb >= Full)
			{
				for (const FMoveOption& Option : Battle->GetMovable(*Unit))
				{
					Mark(Option.Cell, Option.bMerge ? MergeColor : MoveColor);
				}
				if (!State.bAutoAttack)
				{
					for (const FAttackTarget& Target : Battle->GetAttackTargets(*Unit))
					{
						Mark(Target.Cell, AttackColor);
					}
				}
			}
		}
		break;
	case EBattleSelect::Belt:
		for (const FCell& Cell : Battle->GetDeploySpots(ESide::Player))
		{
			Mark(Cell, MoveColor);
		}
		break;
	case EBattleSelect::Card:
		for (const FCell& Cell : Battle->GetCardTargets(SelectedCard))
		{
			Mark(Cell, SwapFirst.IsSet() && SwapFirst.GetValue() == Cell ? SelectColor : CardColor);
		}
		break;
	default:
		break;
	}
}

void ABattleView::AddFloater(const FVector& World, const FString& Text, const FLinearColor& Color)
{
	FBattleFloater Floater;
	Floater.World = World;
	Floater.Text = Text;
	Floater.Color = Color;
	Floaters.Add(Floater);
}

void ABattleView::ProcessEvents()
{
	FBattle* Battle = GetBattle();
	const TArray<FBattleEvent>& Events = Battle->GetEvents();
	for (; NextEvent < Events.Num(); ++NextEvent)
	{
		ProcessEvent(Events[NextEvent]);
	}
}

void ABattleView::ProcessEvent(const FBattleEvent& Event)
{
	const FLinearColor DamageColor(1.f, 0.1f, 0.05f);
	// 走路的蹦跳由单位自己看位置变化来播，这里只管攻击、受击、合成、死亡
	const auto Attack = [this](int32 UnitId, FCell Target)
	{
		if (APaperUnitActor* Actor = FindUnitActor(UnitId))
		{
			Actor->PlayAttack(CellToWorld(Target));
		}
	};
	const auto Hit = [this](int32 UnitId)
	{
		if (APaperUnitActor* Actor = FindUnitActor(UnitId))
		{
			Actor->PlayHit();
		}
	};
	switch (Event.Type)
	{
	case EBattleEvent::UnitHit:
		Attack(Event.UnitId, Event.B);
		Hit(Event.TargetId);
		AddFloater(CellToWorld(Event.B), FString::Printf(TEXT("-%d"), Event.Value), DamageColor);
		break;
	case EBattleEvent::Dodged:
		Attack(Event.UnitId, Event.B);
		AddFloater(CellToWorld(Event.B), TEXT("MISS"), FLinearColor::White);
		break;
	case EBattleEvent::BaseHit:
		Attack(Event.UnitId, Event.B);
		AddFloater(CellToWorld(Event.B), FString::Printf(TEXT("-%d"), Event.Value), DamageColor);
		break;
	case EBattleEvent::BaseFired:
		Hit(Event.TargetId);
		if (APaperUnitActor* Target = FindUnitActor(Event.TargetId))
		{
			AddFloater(Target->GetActorLocation(), FString::Printf(TEXT("-%d"), Event.Value), DamageColor);
		}
		break;
	case EBattleEvent::UnitDied:
		if (APaperUnitActor* Actor = FindUnitActor(Event.UnitId))
		{
			Actor->PlayDie(DeathSeconds);
			DyingActors.Add(Actor, DeathSeconds);
		}
		break;
	case EBattleEvent::Merged:
		if (APaperUnitActor* Target = FindUnitActor(Event.TargetId))
		{
			Target->PlayMerge();
		}
		if (APaperUnitActor* Actor = FindUnitActor(Event.UnitId))
		{
			Actor->SetActorLocation(CellToWorld(Event.B));
			Actor->PlayDie(MergeSeconds);
			DyingActors.Add(Actor, MergeSeconds);
		}
		break;
	case EBattleEvent::FishDropped:
		AddFloater(CellToWorld(Event.A), TEXT("+1"), FLinearColor(1.f, 0.7f, 0.05f));
		break;
	case EBattleEvent::Undone:
		ClearSelection();
		break;
	default:
		break;
	}
}

void ABattleView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bArtLoaded || !GetBattle())
	{
		return;
	}
	SyncCamera(DeltaSeconds);
	ProcessEvents();
	// 大本营升级或撤回后换城堡图
	if (GetBattle()->GetLevel().bHasPlayerBase && (GetBattle()->GetState().PlayerBaseLevel >= 2 ? 2 : 1) != ShownPlayerTier)
	{
		RebuildScene();
		ShownTerrain.Reset();
	}
	SyncUnits(DeltaSeconds);
	SyncTerrain();
	SyncHighlights();

	for (int32 Index = Floaters.Num() - 1; Index >= 0; --Index)
	{
		Floaters[Index].Age += DeltaSeconds;
		if (Floaters[Index].Age > FloaterSeconds)
		{
			Floaters.RemoveAt(Index);
		}
	}

	// 选中的单位没了就取消选中
	FBattle* Battle = GetBattle();
	if (Select == EBattleSelect::Unit && !Battle->FindUnit(SelectedUnit))
	{
		ClearSelection();
	}
	if (Select == EBattleSelect::Belt && !Battle->GetState().PlayerBelt.IsValidIndex(SelectedSlot))
	{
		ClearSelection();
	}
}

void ABattleView::SyncCamera(float DeltaSeconds)
{
	// 相机只平移一点点，让站着的东西和地面产生视差。鼠标在屏幕中间时就是默认视角，和效果图一致。
	FVector Target = FVector::ZeroVector;
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);
	float MouseX = 0.f, MouseY = 0.f;
	int32 Width = 0, Height = 0;
	if (CameraOverride.IsSet())
	{
		Target = Art.CameraRight() * (CameraOverride->X * Art.SwayX) + FVector(-CameraOverride->Y * Art.SwayY, 0.0, 0.0);
	}
	else if (Controller && Controller->GetMousePosition(MouseX, MouseY))
	{
		Controller->GetViewportSize(Width, Height);
		if (Width > 0 && Height > 0)
		{
			const double NormalX = FMath::Clamp(MouseX / Width * 2.0 - 1.0, -1.0, 1.0);
			const double NormalY = FMath::Clamp(MouseY / Height * 2.0 - 1.0, -1.0, 1.0);
			Target = Art.CameraRight() * (NormalX * Art.SwayX) + FVector(-NormalY * Art.SwayY, 0.0, 0.0);
		}
	}
	CameraSway = FMath::VInterpTo(CameraSway, Target, DeltaSeconds, 3.f);

	// 开场从稍远处推进来
	IntroAge = FMath::Min(IntroAge + DeltaSeconds, (float)Art.IntroSeconds);
	const double IntroRatio = Art.IntroSeconds > 0.0 ? 1.0 - IntroAge / Art.IntroSeconds : 0.0;
	const FVector Intro = -Art.CameraForward() * (Art.IntroPush * IntroRatio * IntroRatio);

	SetActorLocation(Art.CameraPos + CameraSway + Intro);
}

void ABattleView::ClearSelection()
{
	Select = EBattleSelect::None;
	SelectedUnit = INDEX_NONE;
	SelectedSlot = INDEX_NONE;
	SwapFirst.Reset();
}

void ABattleView::SelectBelt(int32 Slot)
{
	FBattle* Battle = GetBattle();
	if (!Battle || !Battle->GetState().PlayerBelt.IsValidIndex(Slot))
	{
		return;
	}
	ClearSelection();
	Select = EBattleSelect::Belt;
	SelectedSlot = Slot;
}

void ABattleView::BeginCard(ECard Card)
{
	ClearSelection();
	Select = EBattleSelect::Card;
	SelectedCard = Card;
}

void ABattleView::ApplyCommand(const FBattleCommand& Command)
{
	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->ApplyCommand(Command);
	}
}

void ABattleView::ClickGround(const FVector& World)
{
	ClickCell(WorldToCell(World));
}

bool ABattleView::IsBaseGuideOn() const
{
	FBattle* Battle = GetBattle();
	if (!Battle)
	{
		return false;
	}
	const FBattleState& State = Battle->GetState();
	return Battle->GetLevel().GuideAction == EGuideAction::Move && !State.bEnemyPaused && State.Result == EBattleResult::Ongoing && State.EnemyBaseHp >= State.EnemyBaseMaxHp;
}

void ABattleView::ClickScreen(const FVector2D& Mouse, const FVector& Ground, const APlayerController* Controller)
{
	FBattle* Battle = GetBattle();
	if (!Battle)
	{
		return;
	}
	const FCell GroundCell = WorldToCell(Ground);
	// 放地形卡、部署传送带的猫时点的是格子本身
	if (!Controller || Select == EBattleSelect::Card || Select == EBattleSelect::Belt)
	{
		ClickCell(GroundCell);
		return;
	}
	// 选中的猫能对鼠标下这一格行动（高亮着的格子）时就按这一格，不让前排猫的头挡住要走的格子
	if (const FUnit* Selected = Select == EBattleSelect::Unit ? Battle->FindUnit(SelectedUnit) : nullptr)
	{
		if (Selected->Atb >= Battle->GetRules().AtbFull)
		{
			const bool bAttack = !Battle->GetState().bAutoAttack && Battle->GetAttackTargets(*Selected).ContainsByPredicate([GroundCell](const FAttackTarget& Target) { return Target.Cell == GroundCell; });
			const bool bMove = Battle->GetMovable(*Selected).ContainsByPredicate([GroundCell](const FMoveOption& Option) { return Option.Cell == GroundCell; });
			if (bAttack || bMove)
			{
				ClickCell(GroundCell);
				return;
			}
		}
	}
	ClickCell(PickCell(Mouse, Ground, Controller));
}

FCell ABattleView::PickCell(const FVector2D& Mouse, const FVector& Ground, const APlayerController* Controller) const
{
	FBattle* Battle = GetBattle();
	const FBattleState& State = Battle->GetState();
	const FCell GroundCell = WorldToCell(Ground);

	// 1. 单位的图框（原来的范围）：几只叠在一起时取离相机最近、画在最上面的那只
	const FUnit* Front = nullptr;
	double FrontDepth = TNumericLimits<double>::Max();
	for (const FUnit& Unit : State.Units)
	{
		const APaperUnitActor* Actor = FindUnitActor(Unit.Id);
		if (!Actor)
		{
			continue;
		}
		const FBox2D Rect = Actor->GetPickRect(Controller, false);
		const double Depth = Art.DepthOf(Actor->GetActorLocation());
		if (Rect.bIsValid && Rect.IsInside(Mouse) && Depth < FrontDepth)
		{
			Front = &Unit;
			FrontDepth = Depth;
		}
	}
	if (Front)
	{
		return Front->Cell();
	}

	// 2. 脚下格子上有单位，或者就是大本营的凸出格
	if (Battle->UnitAt(GroundCell) || GroundCell == State.EnemyBaseCell || GroundCell == State.PlayerBaseCell)
	{
		return GroundCell;
	}

	// 3. 敌方城堡的图（大小两档城堡都按各自的图）
	if (EnemyCastleCorners.Num() > 0 && State.EnemyBaseHp > 0)
	{
		FBox2D Castle(ForceInit);
		for (const FVector& Corner : EnemyCastleCorners)
		{
			FVector2D Screen;
			if (Controller->ProjectWorldLocationToScreen(Corner, Screen, true))
			{
				Castle += Screen;
			}
		}
		if (Castle.bIsValid && Castle.IsInside(Mouse))
		{
			return State.EnemyBaseCell;
		}
	}

	// 4. 放大一圈的范围：只有一只单位的放大范围点到才算它；两只的放大范围重叠就不认，退回地面格子
	const FVector2D Flat = Art.WorldToFlat(Ground) - Board.Origin;
	const double Grow = APaperUnitActor::GetPickCellExpand();
	const FUnit* Near = nullptr;
	int32 NearCount = 0;
	for (const FUnit& Unit : State.Units)
	{
		const APaperUnitActor* Actor = FindUnitActor(Unit.Id);
		if (!Actor)
		{
			continue;
		}
		const FBox2D Rect = Actor->GetPickRect(Controller, true);
		const bool bInRect = Rect.bIsValid && Rect.IsInside(Mouse);
		const double CellX = Flat.X / Board.Cell.X - Unit.Col;
		const double CellY = Flat.Y / Board.Cell.Y - Unit.Row;
		const bool bInCell = CellX >= -Grow && CellX <= 1.0 + Grow && CellY >= -Grow && CellY <= 1.0 + Grow;
		if (bInRect || bInCell)
		{
			Near = &Unit;
			++NearCount;
		}
	}
	return NearCount == 1 ? Near->Cell() : GroundCell;
}

void ABattleView::ClickCell(FCell Cell)
{
	FBattle* Battle = GetBattle();
	if (!Battle || Battle->GetState().Result != EBattleResult::Ongoing)
	{
		return;
	}
	FBattleCommand Command;

	if (Select == EBattleSelect::Card)
	{
		const TArray<FCell> Targets = Battle->GetCardTargets(SelectedCard);
		if (!Targets.Contains(Cell))
		{
			ClearSelection();
			return;
		}
		if (SelectedCard == ECard::Swap && !SwapFirst.IsSet())
		{
			SwapFirst = Cell;
			return;
		}
		Command.Type = EBattleCommand::PlayCard;
		Command.Card = SelectedCard;
		Command.A = SelectedCard == ECard::Swap ? SwapFirst.GetValue() : Cell;
		Command.B = Cell;
		ApplyCommand(Command);
		ClearSelection();
		return;
	}

	if (Select == EBattleSelect::Belt)
	{
		if (Battle->GetDeploySpots(ESide::Player).Contains(Cell))
		{
			Command.Type = EBattleCommand::Deploy;
			Command.Slot = SelectedSlot;
			Command.A = Cell;
			ApplyCommand(Command);
		}
		ClearSelection();
		return;
	}

	const FUnit* Clicked = Battle->UnitAt(Cell);
	if (Select == EBattleSelect::Unit)
	{
		if (const FUnit* Unit = Battle->FindUnit(SelectedUnit))
		{
			const FCell From = Unit->Cell();
			if (Unit->Atb >= Battle->GetRules().AtbFull)
			{
				if (!Battle->GetState().bAutoAttack && Battle->GetAttackTargets(*Unit).ContainsByPredicate([Cell](const FAttackTarget& Target) { return Target.Cell == Cell; }))
				{
					Command.Type = EBattleCommand::Attack;
					Command.A = From;
					Command.B = Cell;
					ApplyCommand(Command);
					ClearSelection();
					return;
				}
				if (Battle->GetMovable(*Unit).ContainsByPredicate([Cell](const FMoveOption& Option) { return Option.Cell == Cell; }))
				{
					Command.Type = EBattleCommand::Move;
					Command.A = From;
					Command.B = Cell;
					ApplyCommand(Command);
					ClearSelection();
					return;
				}
			}
		}
	}

	if (Clicked && Clicked->Side == ESide::Player)
	{
		Select = EBattleSelect::Unit;
		SelectedUnit = Clicked->Id;
		return;
	}
	ClearSelection();
}
