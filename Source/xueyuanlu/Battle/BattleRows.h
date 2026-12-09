// DataTable 的行结构。字段和 Data/*.csv 的表头一一对应，修改后要重跑 Tools/Data/import_tables.py。

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "BattleRows.generated.h"

USTRUCT()
struct FCatUnitRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Atk = 0;
	UPROPERTY(EditAnywhere) int32 Hp = 0;
	UPROPERTY(EditAnywhere) int32 Move = 0;
};

USTRUCT()
struct FCatElementRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Speed = 0;
	UPROPERTY(EditAnywhere) double AtkCoef = 1.0;
	UPROPERTY(EditAnywhere) FString Beats;
};

USTRUCT()
struct FCatTerrainRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Passable = 1;
	UPROPERTY(EditAnywhere) double DamageTakenMult = 1.0;
	UPROPERTY(EditAnywhere) double DodgeChance = 0.0;
	UPROPERTY(EditAnywhere) FString BoostElement;
	UPROPERTY(EditAnywhere) double BoostMult = 1.0;
	UPROPERTY(EditAnywhere) FString WeakElement;
	UPROPERTY(EditAnywhere) double WeakMult = 1.0;
};

USTRUCT()
struct FCatBaseTierRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Hp = 0;
	UPROPERTY(EditAnywhere) int32 Atk = 0;
	UPROPERTY(EditAnywhere) int32 Range = 1;
};

USTRUCT()
struct FCatBossRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Element;
	UPROPERTY(EditAnywhere) int32 Hp = 0;
	UPROPERTY(EditAnywhere) int32 Atk = 0;
	UPROPERTY(EditAnywhere) int32 Move = 0;
};

USTRUCT()
struct FCatConstantRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) double Value = 0.0;
};

USTRUCT()
struct FCatArtLayerRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Kind;
	UPROPERTY(EditAnywhere) FString Group;
	UPROPERTY(EditAnywhere) double X = 0.0;
	UPROPERTY(EditAnywhere) double Y = 0.0;
	UPROPERTY(EditAnywhere) double W = 0.0;
	UPROPERTY(EditAnywhere) double H = 0.0;
	UPROPERTY(EditAnywhere) int32 Order = 0;
	UPROPERTY(EditAnywhere) double CellX = 0.0;
	UPROPERTY(EditAnywhere) double FootY = 0.0;
};

USTRUCT()
struct FCatBoardRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Texture;
	UPROPERTY(EditAnywhere) double X0 = 0.0;
	UPROPERTY(EditAnywhere) double Y0 = 0.0;
	UPROPERTY(EditAnywhere) double CellW = 0.0;
	UPROPERTY(EditAnywhere) double CellH = 0.0;
	UPROPERTY(EditAnywhere) double PlayerDX = 0.0;
	UPROPERTY(EditAnywhere) double PlayerDY = 0.0;
	UPROPERTY(EditAnywhere) double EnemyDX = 0.0;
	UPROPERTY(EditAnywhere) double EnemyDY = 0.0;
};

USTRUCT()
struct FCatUiRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Space; // home / settings 是屏幕比例，canvas 是关卡画布坐标
	UPROPERTY(EditAnywhere) double X = 0.0;
	UPROPERTY(EditAnywhere) double Y = 0.0;
	UPROPERTY(EditAnywhere) double W = 0.0;
	UPROPERTY(EditAnywhere) double H = 0.0;
};

USTRUCT()
struct FCatCastleRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Side;
	UPROPERTY(EditAnywhere) int32 Tier = 1;
	UPROPERTY(EditAnywhere) FString Part;
	UPROPERTY(EditAnywhere) double OffsetX = 0.0;
	UPROPERTY(EditAnywhere) double OffsetY = 0.0;
	UPROPERTY(EditAnywhere) double W = 0.0;
	UPROPERTY(EditAnywhere) double H = 0.0;
	UPROPERTY(EditAnywhere) double CornerX = 0.0;
	UPROPERTY(EditAnywhere) double CornerY = 0.0;
};

USTRUCT()
struct FCatTreeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Kind;
	UPROPERTY(EditAnywhere) FString Buff;
	UPROPERTY(EditAnywhere) int32 Val = 0;
	UPROPERTY(EditAnywhere) FString Label;
	UPROPERTY(EditAnywhere) int32 Price = 0;
	UPROPERTY(EditAnywhere) FString Parents;
	UPROPERTY(EditAnywhere) FString Card;
	UPROPERTY(EditAnywhere) FString Elite;
	UPROPERTY(EditAnywhere) double X = 0.0;
	UPROPERTY(EditAnywhere) double Y = 0.0;
};

USTRUCT()
struct FCatMapNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Type;
	UPROPERTY(EditAnywhere) int32 Col = 0;
	UPROPERTY(EditAnywhere) int32 Row = 0;
	UPROPERTY(EditAnywhere) int32 Num = 0;
	UPROPERTY(EditAnywhere) FString Level;
	UPROPERTY(EditAnywhere) FString Pre;
	UPROPERTY(EditAnywhere) int32 Branch = 0;
};

USTRUCT()
struct FCatMapCellRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 Col = 0;
	UPROPERTY(EditAnywhere) int32 Row = 0;
	UPROPERTY(EditAnywhere) FString Terrain;
};

USTRUCT()
struct FCatMapEdgeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) int32 FromCol = 0;
	UPROPERTY(EditAnywhere) int32 FromRow = 0;
	UPROPERTY(EditAnywhere) int32 ToCol = 0;
	UPROPERTY(EditAnywhere) int32 ToRow = 0;
};

USTRUCT()
struct FCatStoryRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Title;
	UPROPERTY(EditAnywhere) FString Text;
	// 剧情图，分号隔开，按播放顺序；对应 /Game/Art/Story/T_<名字>
	UPROPERTY(EditAnywhere) FString Images;
};

USTRUCT()
struct FCatLevelRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere) FString Type;
	UPROPERTY(EditAnywhere) int32 Cols = 0;
	UPROPERTY(EditAnywhere) int32 Rows = 0;
	UPROPERTY(EditAnywhere) int32 BaseRow = 0;
	UPROPERTY(EditAnywhere) FString EnemyBaseTier;
	UPROPERTY(EditAnywhere) FString PlayerBaseTier;
	UPROPERTY(EditAnywhere) int32 HasPlayerBase = 0;
	UPROPERTY(EditAnywhere) int32 PlayerPool = 0;
	UPROPERTY(EditAnywhere) int32 EnemyPool = 0;
	UPROPERTY(EditAnywhere) int32 PlayerBeltInterval = 0;
	UPROPERTY(EditAnywhere) int32 EnemyBeltInterval = 0;
	UPROPERTY(EditAnywhere) int32 PlayerBeltPreset = 0;
	UPROPERTY(EditAnywhere) int32 EnemyBeltPreset = 0;
	UPROPERTY(EditAnywhere) int32 HasCard = 0;
	UPROPERTY(EditAnywhere) FString FixedCard;
	UPROPERTY(EditAnywhere) FString Terrains;
	UPROPERTY(EditAnywhere) FString PlayerUnits;
	UPROPERTY(EditAnywhere) int32 PlayerRandom = 0;
	UPROPERTY(EditAnywhere) FString EnemyUnits;
	UPROPERTY(EditAnywhere) int32 EnemyRandom = 0;
	UPROPERTY(EditAnywhere) FString Boss;
	UPROPERTY(EditAnywhere) FString Mechanic;
	UPROPERTY(EditAnywhere) FString GuideAction;
	// 引导操作要做几次才放开敌人，空或 0 当 1
	UPROPERTY(EditAnywhere) int32 GuideCount = 0;
	UPROPERTY(EditAnywhere) int32 FirstKillDrop = 0;
	UPROPERTY(EditAnywhere) int32 StartFull = 0;
	UPROPERTY(EditAnywhere) int32 AiTier = 1;
	UPROPERTY(EditAnywhere) FString Tip;
};
