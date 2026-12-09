// 战斗规则的基础类型：枚举、配置、状态、指令、事件。只依赖 Core，不碰 Actor 与渲染。

#pragma once

#include "CoreMinimal.h"
#include "Math/RandomStream.h"

enum class EElement : uint8 { Fire, Wind, Water, Hero, Count };
enum class ETerrain : uint8 { None, Water, Lava, High, Grass, Rift, Count };
enum class ECard : uint8 { Water, High, Lava, Grass, Rift, Swap, Count };
enum class ESide : uint8 { Player, Enemy };
enum class ELevelType : uint8 { Battle, Elite, Boss };
enum class EMechanic : uint8 { None, Tide };
// 引导关里，玩家做完这个操作敌人才开始行动。Manual 表示由表现层放完引导后发指令解除。
enum class EGuideAction : uint8 { None, Attack, Move, Merge, Deploy, Card, Manual };
enum class EBattleResult : uint8 { Ongoing, Win, Lose };

// 随机按用途分流：某一路多掷一次不影响其他路。
enum class ERandomStream : uint8 { PlayerElement, EnemyElement, Dodge, AiTie, EnemyCard, FishDrop, EliteEvolve, Count };

struct FCell
{
	int32 Col = -1;
	int32 Row = -1;

	bool operator==(const FCell& Other) const { return Col == Other.Col && Row == Other.Row; }
};

struct FUnitStats
{
	int32 Atk = 0;
	int32 Hp = 0;
	int32 Move = 0;
};

struct FElementStats
{
	int32 Speed = 0;
	double AtkCoef = 1.0;
	EElement Beats = EElement::Count;
};

struct FTerrainStats
{
	bool bPassable = true;
	double DamageTakenMult = 1.0;
	double DodgeChance = 0.0;
	EElement BoostElement = EElement::Count;
	double BoostMult = 1.0;
	EElement WeakElement = EElement::Count;
	double WeakMult = 1.0;
};

struct FBaseTier
{
	int32 Hp = 0;
	int32 Atk = 0;
	int32 Range = 1;
	FName Id; // weak / mid / strong，表现层按它选城堡图
};

struct FBossStats
{
	EElement Element = EElement::Water;
	int32 Hp = 0;
	int32 Atk = 0;
	int32 Move = 0;
};

// 全局数值。全部来自 DataTable，这里不写默认数。
struct FRulesConfig
{
	FUnitStats Units[3];
	FUnitStats EliteUnits[2];
	FElementStats Elements[(int32)EElement::Count];
	FTerrainStats Terrains[(int32)ETerrain::Count];

	double StepSeconds = 0;
	int32 AtbFull = 0;
	int32 BaseSpeed = 0;
	int32 BeltCapacity = 0;
	int32 EnemyDeployInterval = 0;
	int32 EnemyCardInterval = 0;
	double EnemyCardChance = 0;
	int32 EnemyCardUses = 0;
	int32 BaseCardUses = 0;
	double EnemyChapterElementChance = 0;
	double CounterMult = 0;
	double CounteredMult = 0;
	double DropRate[3] = { 0, 0, 0 };
	int32 CatCost = 0;
	int32 EliteCatCost = 0;
	int32 UpgradeCost = 0;
	int32 UpgradeHp = 0;
	int32 UpgradeAtk = 0;
	double EliteEvolveChance = 0;
	int32 TideInterval = 0;
	int32 SwapMaxCol = 0;
	int32 AiKillBonus = 0;
	int32 AiCounterBonus = 0;
	int32 AiTargetCounterBonus = 0;
	int32 AiMoveCounteredPenalty = 0;
	int32 AiMoveMergeBonus = 0;
	int32 AiProgressWeight = 0;
	int32 AiTerrainBonus = 0;
	int32 AiCoverBonus = 0;
	int32 AiTideAvoidPenalty = 0;
	int32 AiTideAvoidTicks = 0;
	int32 AiDefendRange = 0;
	int32 AiDefendCount = 0;
	int32 AiRaidEvery = 1;
	int32 AiRaidBaseBonus = 0;
	double AiIntentRatio = 0;
	double StarHpRatio2 = 0;
	double StarHpRatio3 = 0;
	int32 StarLostUnits2 = 0;
	int32 RewardBattle = 0;
	int32 RewardElite = 0;
	int32 RewardBoss = 0;
	double StarMult[3] = { 0, 0, 0 };
	int32 FishReward = 0;
	int32 FishRewardCap = 0;
	double FirstClearRatio = 0;
	int32 LoseShards[3] = { 0, 0, 0 }; // 输了按杀敌数给碎片：Lv1、Lv2、Lv3 各一只给多少（Boss 算 Lv3）
};

struct FLevelTerrain
{
	ETerrain Terrain = ETerrain::None;
	FCell Cell;
};

struct FLevelUnit
{
	EElement Element = EElement::Fire;
	int32 Level = 1;
};

struct FLevelConfig
{
	FName Id;
	ELevelType Type = ELevelType::Battle;
	int32 Cols = 0;
	int32 Rows = 0;
	int32 BaseRow = 0; // 大本营在棋盘外左右两侧，这是它所在的行
	FBaseTier EnemyBase;
	FBaseTier PlayerBase;
	bool bHasPlayerBase = false;
	int32 PlayerPool = 0; // -1 表示无限
	int32 EnemyPool = 0;
	int32 PlayerBeltInterval = 0; // 0 表示这一关没有传送带
	int32 EnemyBeltInterval = 0;
	int32 PlayerBeltPreset = 0;
	int32 EnemyBeltPreset = 0;
	bool bHasCard = false;
	TOptional<ECard> FixedCard;
	TArray<FLevelTerrain> Terrains;
	TArray<FLevelUnit> PlayerUnits;
	int32 PlayerRandom = 0;
	TArray<FLevelUnit> EnemyUnits;
	int32 EnemyRandom = 0;
	TOptional<FBossStats> Boss;
	EMechanic Mechanic = EMechanic::None;
	EGuideAction GuideAction = EGuideAction::None;
	int32 GuideCount = 1; // 引导操作要做几次才放开敌人（b3 合成两次）
	bool bFirstKillDrop = false;
	bool bStartFull = false;
	int32 AiTier = 1;
	FString Tip;
};

// 局外带进战斗的东西。S4 由存档填写。
struct FBattleSetup
{
	int32 Seed = 0;
	int32 BuffAtk = 0;
	int32 BuffHp = 0;
	int32 BuffSpeed = 0;
	TArray<ECard> Hand;
	int32 CardUses = 0;
	TArray<EElement> UnlockedElites;
	EElement ChapterElement = EElement::Water;
};

enum class EUnitIntent : uint8 { None, Attack, Move, Merge };

// 敌人下一步要做什么。行动条快满时定下并锁定，表现层显示给玩家看。
struct FUnitIntent
{
	EUnitIntent Type = EUnitIntent::None;
	FCell Cell;
	int32 TargetId = INDEX_NONE;
	bool bLocked = false;
};

struct FUnit
{
	int32 Id = 0;
	ESide Side = ESide::Player;
	EElement Element = EElement::Fire;
	int32 Level = 1;
	bool bElite = false;
	bool bBoss = false;
	int32 Hp = 0;
	int32 MaxHp = 0;
	int32 Atk = 0;
	int32 Move = 0;
	int32 Speed = 0;
	int32 Atb = 0;
	int32 Col = -1;
	int32 Row = -1;
	int32 GoalUnitId = INDEX_NONE;
	FUnitIntent Intent;

	FCell Cell() const { return FCell{ Col, Row }; }
};

struct FMoveOption
{
	FCell Cell;
	bool bMerge = false;
};

struct FAttackTarget
{
	FCell Cell;
	int32 UnitId = INDEX_NONE; // INDEX_NONE 表示目标是大本营
};

// 撤回靠整份拷贝这个结构，所以一局的全部可变状态（含随机流）都放这里。
struct FBattleState
{
	int32 Tick = 0;
	int32 Cols = 0;
	int32 Rows = 0;
	TArray<ETerrain> Terrain;
	TArray<FUnit> Units;
	TArray<FUnit> PlayerBelt;
	TArray<FUnit> EnemyBelt;
	int32 PlayerPool = 0;
	int32 EnemyPool = 0;
	FCell PlayerBaseCell;
	FCell EnemyBaseCell;
	int32 PlayerBaseHp = 0;
	int32 PlayerBaseMaxHp = 0;
	int32 PlayerBaseAtk = 0;
	int32 PlayerBaseLevel = 1;
	int32 PlayerBaseAtb = 0;
	int32 EnemyBaseHp = 0;
	int32 EnemyBaseMaxHp = 0;
	int32 EnemyBaseAtk = 0;
	int32 EnemyBaseAtb = 0;
	int32 BaseSpeed = 0;
	int32 Fish = 0;
	int32 CardUses = 0;
	int32 EnemyCardUses = 0;
	int32 PlayerLost = 0;
	int32 NextUnitId = 1;
	int32 Stars = 0;
	bool bEnemyPaused = false;
	int32 GuideDone = 0; // 引导操作已做了几次
	int32 Kills[3] = { 0, 0, 0 }; // 本局死掉的敌人，按等级计（输了换碎片用）
	bool bAutoAttack = false;
	bool bPauseOnPlayerFull = false;
	bool bFirstKillDropped = false;
	bool bTideHigh = false;
	TArray<FCell> TideCells;
	EBattleResult Result = EBattleResult::Ongoing;
	FRandomStream Streams[(int32)ERandomStream::Count];
};

enum class EBattleCommand : uint8
{
	Move,        // A 走到 B；B 是可合成的友军时就是合成
	Attack,      // A 攻击 B
	Deploy,      // 传送带 Slot 部署到 A
	PlayCard,    // 对 A 用 Card；交换卡还要 B
	RedeemCat,   // 花魔法石换 Element 的猫，bFlag 为精英
	UpgradeBase,
	Undo,
	ReleaseGuide,
	SetAutoAttack,    // bFlag
	SetPauseOnFull,   // bFlag
	SetBaseSpeed,     // Value
	ForceWin,
	ForceLose,
	GiveFish,         // GM：加 Value 颗魔法石
};

struct FBattleCommand
{
	EBattleCommand Type = EBattleCommand::Move;
	int32 Tick = 0; // 由 Apply 填写，重放时据此把时间推到同一步
	FCell A;
	FCell B;
	int32 Slot = 0;
	int32 Value = 0;
	ECard Card = ECard::Water;
	EElement Element = EElement::Fire;
	bool bFlag = false;
};

enum class EBattleEvent : uint8
{
	Started,
	BeltAdded,
	Deployed,
	Moved,
	Merged,
	UnitHit,
	Dodged,
	UnitDied,
	BaseHit,
	BaseFired,
	FishDropped,
	FishSpent,
	BaseUpgraded,
	TerrainChanged,
	CellsSwapped,
	TideChanged,
	GuideReleased,
	Undone,
	Ended,
};

// 发给表现层与日志。表现层只看事件和状态，不改状态。
struct FBattleEvent
{
	EBattleEvent Type = EBattleEvent::Started;
	int32 Tick = 0;
	ESide Side = ESide::Player;
	int32 UnitId = INDEX_NONE;
	int32 TargetId = INDEX_NONE;
	EElement Element = EElement::Count;
	int32 Level = 0;
	FCell A;
	FCell B;
	int32 Value = 0;
	ETerrain Terrain = ETerrain::None;
};

struct FBattleReward
{
	int32 Base = 0;
	double Mult = 1.0;
	int32 BaseGold = 0;
	int32 Fish = 0;
	int32 First = 0;
	int32 Total = 0;
};
