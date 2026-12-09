// 敌人 AI：行动条快满时定下要做什么（意图）并锁定，满条时执行。
// 优先级是攻击 > 合成 > 移动；移动给可走的格子打分。估分不掷草丛骰子（D3）。
// 档位由关卡表给：1 只追人，2 加地形判断、合成和用卡，3 再加回防、拆家和裂谷堵路。

#include "Battle.h"

#include "BattleInternal.h"

namespace
{
	const int32 TierMid = 2;
	const int32 TierHigh = 3;
}

bool FBattle::UnitFrozen(const FUnit& Unit) const
{
	return !Unit.bBoss && InTide(Unit.Cell());
}

void FBattle::LockIntents()
{
	const int32 LockAt = FMath::CeilToInt32(Rules.AtbFull * Rules.AiIntentRatio);
	TArray<int32> Ids;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side == ESide::Enemy && Unit.Atb >= LockAt && !Unit.Intent.bLocked && !UnitFrozen(Unit))
		{
			Ids.Add(Unit.Id);
		}
	}
	for (int32 Id : Ids)
	{
		const FUnitIntent Intent = DecideIntent(*FindUnit(Id));
		FUnit* Unit = FindUnitMutable(Id);
		Unit->Intent = Intent;
		Unit->Intent.bLocked = true;
	}
}

bool FBattle::IntentStillValid(const FUnit& Unit) const
{
	const FUnitIntent& Intent = Unit.Intent;
	switch (Intent.Type)
	{
	case EUnitIntent::Attack:
		return GetAttackTargets(Unit).ContainsByPredicate([&Intent](const FAttackTarget& Target)
		{
			return Target.UnitId == Intent.TargetId && Target.Cell == Intent.Cell;
		});
	case EUnitIntent::Move:
		return GetMovable(Unit).ContainsByPredicate([&Intent](const FMoveOption& Option)
		{
			return !Option.bMerge && Option.Cell == Intent.Cell;
		});
	case EUnitIntent::Merge:
	{
		const FUnit* Other = FindUnit(Intent.TargetId);
		return Other && CanMerge(Unit, *Other) && FMath::Abs(Other->Col - Unit.Col) + FMath::Abs(Other->Row - Unit.Row) == 1;
	}
	default:
		return false;
	}
}

FUnitIntent FBattle::DecideIntent(const FUnit& Unit)
{
	FUnitIntent Intent;

	const TArray<FAttackTarget> Targets = GetAttackTargets(Unit);
	if (Targets.Num() > 0)
	{
		const FAttackTarget Target = ChooseTarget(Unit, Targets);
		Intent.Type = EUnitIntent::Attack;
		Intent.Cell = Target.Cell;
		Intent.TargetId = Target.UnitId;
		return Intent;
	}

	if (Level.AiTier >= TierMid)
	{
		for (const FCell& Dir : CatRules::Dirs)
		{
			const FUnit* Other = UnitAt(FCell{ Unit.Col + Dir.Col, Unit.Row + Dir.Row });
			if (Other && CanMerge(Unit, *Other))
			{
				Intent.Type = EUnitIntent::Merge;
				Intent.Cell = Other->Cell();
				Intent.TargetId = Other->Id;
				return Intent;
			}
		}
	}

	const TOptional<FCell> Goal = ChooseEnemyGoal(Unit);
	if (Goal.IsSet())
	{
		const TOptional<FCell> Next = BestEnemyMove(Unit, Goal.GetValue());
		if (Next.IsSet())
		{
			Intent.Type = EUnitIntent::Move;
			Intent.Cell = Next.GetValue();
		}
	}
	return Intent;
}

void FBattle::EnemyAct(int32 UnitId)
{
	const FUnit* Unit = FindUnit(UnitId);
	if (!Unit)
	{
		return;
	}
	if (UnitFrozen(*Unit))
	{
		FindUnitMutable(UnitId)->Intent = FUnitIntent();
		return;
	}

	const FUnitIntent Intent = IntentStillValid(*Unit) ? Unit->Intent : DecideIntent(*Unit);
	FindUnitMutable(UnitId)->Intent = FUnitIntent();

	switch (Intent.Type)
	{
	case EUnitIntent::Attack:
		DoAttack(UnitId, FAttackTarget{ Intent.Cell, Intent.TargetId });
		CheckEnd();
		break;
	case EUnitIntent::Merge:
		DoMerge(UnitId, Intent.TargetId);
		break;
	case EUnitIntent::Move:
	{
		FUnit* Mover = FindUnitMutable(UnitId);
		FBattleEvent Event;
		Event.Type = EBattleEvent::Moved;
		Event.Side = ESide::Enemy;
		Event.UnitId = UnitId;
		Event.A = Mover->Cell();
		Event.B = Intent.Cell;
		Mover->Col = Intent.Cell.Col;
		Mover->Row = Intent.Cell.Row;
		Emit(Event);
		break;
	}
	default:
		break;
	}
}

void FBattle::EnemyDeploy()
{
	const TArray<FCell> Spots = GetDeploySpots(ESide::Enemy);
	if (State.EnemyBelt.Num() == 0 || Spots.Num() == 0)
	{
		return;
	}
	FCell Best = Spots[0];
	int32 BestDistance = MAX_int32;
	for (const FCell& Spot : Spots)
	{
		int32 Distance = MAX_int32;
		for (const FUnit& Unit : State.Units)
		{
			if (Unit.Side == ESide::Player)
			{
				Distance = FMath::Min(Distance, FMath::Abs(Spot.Col - Unit.Col) + FMath::Abs(Spot.Row - Unit.Row));
			}
		}
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Spot;
		}
	}
	FUnit Unit = State.EnemyBelt[0];
	State.EnemyBelt.RemoveAt(0);
	Unit.Col = Best.Col;
	Unit.Row = Best.Row;
	State.Units.Add(Unit);
	FBattleEvent Event;
	Event.Type = EBattleEvent::Deployed;
	Event.Side = ESide::Enemy;
	Event.UnitId = Unit.Id;
	Event.Element = Unit.Element;
	Event.Level = Unit.Level;
	Event.A = Best;
	Emit(Event);
}

bool FBattle::CanCrossBoard() const
{
	// 只看地形：我方最左列能不能走到敌方大本营紧贴的格子。
	TBitArray<> Seen(false, State.Cols * State.Rows);
	TArray<FCell> Queue;
	for (int32 Row = 0; Row < State.Rows; ++Row)
	{
		const FCell Cell{ 0, Row };
		if (!IsBlocked(Cell))
		{
			Seen[CellIndex(Cell)] = true;
			Queue.Add(Cell);
		}
	}
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		if (CanHitBase(Queue[Head], ESide::Enemy))
		{
			return true;
		}
		for (const FCell& Dir : CatRules::Dirs)
		{
			const FCell Cell{ Queue[Head].Col + Dir.Col, Queue[Head].Row + Dir.Row };
			if (InBounds(Cell) && !IsBlocked(Cell) && !Seen[CellIndex(Cell)])
			{
				Seen[CellIndex(Cell)] = true;
				Queue.Add(Cell);
			}
		}
	}
	return false;
}

bool FBattle::TryEnemyRift()
{
	// 我方猫快到大本营时，在它往前走的路上放裂谷。不能把路彻底封死。
	const FUnit* Intruder = nullptr;
	int32 Nearest = Rules.AiDefendRange + 1;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side != ESide::Player)
		{
			continue;
		}
		const int32 Distance = FMath::Abs(Unit.Col - State.EnemyBaseCell.Col) + FMath::Abs(Unit.Row - State.EnemyBaseCell.Row);
		if (Distance <= Nearest)
		{
			Nearest = Distance;
			Intruder = &Unit;
		}
	}
	if (!Intruder)
	{
		return false;
	}
	const FCell From = Intruder->Cell();
	const int32 Here = GoalDistance(From, State.EnemyBaseCell);
	for (const FCell& Dir : CatRules::Dirs)
	{
		const FCell Cell{ From.Col + Dir.Col, From.Row + Dir.Row };
		if (!InBounds(Cell) || TerrainAt(Cell) != ETerrain::None || UnitAt(Cell))
		{
			continue;
		}
		const int32 There = GoalDistance(Cell, State.EnemyBaseCell);
		if (There == INDEX_NONE || (Here != INDEX_NONE && There >= Here))
		{
			continue;
		}
		ETerrain& Slot = State.Terrain[CellIndex(Cell)];
		Slot = ETerrain::Rift;
		if (!CanCrossBoard())
		{
			Slot = ETerrain::None;
			continue;
		}
		--State.EnemyCardUses;
		FBattleEvent Event;
		Event.Type = EBattleEvent::TerrainChanged;
		Event.Side = ESide::Enemy;
		Event.A = Cell;
		Event.Terrain = ETerrain::Rift;
		Emit(Event);
		return true;
	}
	return false;
}

void FBattle::EnemyUseCard()
{
	if (!Level.bHasCard || State.EnemyCardUses <= 0)
	{
		return;
	}
	if (Stream(ERandomStream::EnemyCard).FRand() > Rules.EnemyCardChance)
	{
		return;
	}
	if (Level.AiTier >= TierHigh)
	{
		if (TryEnemyRift())
		{
			return;
		}
		// 高档留最后一次给裂谷：等我方猫快到大本营时再用。
		if (State.EnemyCardUses <= 1)
		{
			return;
		}
	}

	// 给离我方最近的敌人铺对它有利的地形，铺在它下一步要走的方向上。
	const FUnit* Chosen = nullptr;
	int32 Nearest = MAX_int32;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side != ESide::Enemy || Unit.bBoss)
		{
			continue;
		}
		for (const FUnit& Other : State.Units)
		{
			if (Other.Side == ESide::Player)
			{
				const int32 Distance = FMath::Abs(Unit.Col - Other.Col) + FMath::Abs(Unit.Row - Other.Row);
				if (Distance < Nearest)
				{
					Nearest = Distance;
					Chosen = &Unit;
				}
			}
		}
	}
	if (!Chosen)
	{
		return;
	}
	const TOptional<FCell> Goal = ChooseEnemyGoal(*Chosen);
	if (!Goal.IsSet())
	{
		return;
	}
	ETerrain Terrain = ETerrain::High;
	for (int32 Index = 1; Index < (int32)ETerrain::Count; ++Index)
	{
		if (Rules.Terrains[Index].BoostElement == Chosen->Element)
		{
			Terrain = (ETerrain)Index;
		}
	}
	FCell Best;
	int32 BestDistance = MAX_int32;
	for (const FMoveOption& Option : GetMovable(*Chosen))
	{
		if (Option.bMerge || TerrainAt(Option.Cell) != ETerrain::None)
		{
			continue;
		}
		const int32 Distance = GoalDistance(Option.Cell, Goal.GetValue());
		if (Distance != INDEX_NONE && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Option.Cell;
		}
	}
	if (BestDistance == MAX_int32)
	{
		return;
	}
	State.Terrain[CellIndex(Best)] = Terrain;
	--State.EnemyCardUses;
	FBattleEvent Event;
	Event.Type = EBattleEvent::TerrainChanged;
	Event.Side = ESide::Enemy;
	Event.A = Best;
	Event.Terrain = Terrain;
	Emit(Event);
}

FAttackTarget FBattle::ChooseTarget(const FUnit& Attacker, const TArray<FAttackTarget>& Targets) const
{
	FAttackTarget Best = Targets[0];
	int32 BestScore = MIN_int32;
	for (const FAttackTarget& Target : Targets)
	{
		int32 Score = Attacker.Atk;
		if (Target.UnitId == INDEX_NONE)
		{
			if (IsRaider(Attacker))
			{
				Score += Rules.AiRaidBaseBonus;
			}
		}
		else
		{
			const FUnit* Defender = FindUnit(Target.UnitId);
			Score = CalcDamage(Rules, Attacker.Atk, Attacker.Element, TerrainAt(Attacker.Cell()), Defender->Element, TerrainAt(Defender->Cell()), true);
			if (Score >= Defender->Hp)
			{
				Score += Rules.AiKillBonus;
			}
			if (Rules.Elements[(int32)Attacker.Element].Beats == Defender->Element)
			{
				Score += Rules.AiCounterBonus;
			}
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Target;
		}
	}
	return Best;
}

bool FBattle::IsRaider(const FUnit& Unit) const
{
	return Unit.Side == ESide::Enemy && Level.AiTier >= TierHigh && Level.bHasPlayerBase && !Unit.bBoss && Unit.Id % Rules.AiRaidEvery == 0;
}

TOptional<FCell> FBattle::DefenseGoal(const FUnit& Unit) const
{
	// 我方猫离敌方大本营够近时，离它最近的几个敌人回防。
	const FUnit* Intruder = nullptr;
	int32 Nearest = MAX_int32;
	for (const FUnit& Other : State.Units)
	{
		if (Other.Side != ESide::Player)
		{
			continue;
		}
		const int32 Distance = FMath::Abs(Other.Col - State.EnemyBaseCell.Col) + FMath::Abs(Other.Row - State.EnemyBaseCell.Row);
		if (Distance <= Rules.AiDefendRange && Distance < Nearest)
		{
			Nearest = Distance;
			Intruder = &Other;
		}
	}
	if (!Intruder)
	{
		return TOptional<FCell>();
	}
	const auto Away = [Intruder](const FUnit& Other)
	{
		return FMath::Abs(Other.Col - Intruder->Col) + FMath::Abs(Other.Row - Intruder->Row);
	};
	const int32 Mine = Away(Unit);
	int32 Closer = 0;
	for (const FUnit& Other : State.Units)
	{
		if (Other.Side == ESide::Enemy && Other.Id != Unit.Id && (Away(Other) < Mine || (Away(Other) == Mine && Other.Id < Unit.Id)))
		{
			++Closer;
		}
	}
	if (Closer >= Rules.AiDefendCount)
	{
		return TOptional<FCell>();
	}
	return Intruder->Cell();
}

TOptional<FCell> FBattle::ChooseEnemyGoal(const FUnit& Unit)
{
	const ESide OtherSide = Unit.Side == ESide::Enemy ? ESide::Player : ESide::Enemy;
	const FCell OtherBase = OtherSide == ESide::Enemy ? State.EnemyBaseCell : State.PlayerBaseCell;
	const bool bBot = Unit.Side == ESide::Player;
	// 原来低档敌人在没有我方大本营的关里原地守着，我方走近才冲；试玩看着像卡住，去掉（2026-11-19 试玩反馈 Bug 2）

	FUnit* Mutable = FindUnitMutable(Unit.Id);
	if (!bBot && Level.AiTier >= TierHigh)
	{
		const TOptional<FCell> Defense = DefenseGoal(Unit);
		if (Defense.IsSet())
		{
			return Defense;
		}
		if (IsRaider(Unit) && GoalDistance(Unit.Cell(), OtherBase) != INDEX_NONE)
		{
			return OtherBase;
		}
	}

	// 盯住目标：选定后一直追到它死或走不到，不来回换。
	if (const FUnit* Locked = FindUnit(Unit.GoalUnitId))
	{
		if (BfsDistance(Unit.Cell(), Locked->Cell()) != INDEX_NONE)
		{
			return Locked->Cell();
		}
	}

	TOptional<FCell> Best;
	int32 BestScore = MIN_int32;
	int32 BestId = INDEX_NONE;
	for (const FUnit& Other : State.Units)
	{
		if (Other.Side != OtherSide)
		{
			continue;
		}
		const int32 Distance = BfsDistance(Unit.Cell(), Other.Cell());
		if (Distance == INDEX_NONE)
		{
			continue;
		}
		int32 Score = -Distance;
		if (Rules.Elements[(int32)Unit.Element].Beats == Other.Element)
		{
			Score += Rules.AiTargetCounterBonus;
		}
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Other.Cell();
			BestId = Other.Id;
		}
	}
	Mutable->GoalUnitId = BestId;
	if (Best.IsSet())
	{
		return Best;
	}

	const bool bHasBase = OtherSide == ESide::Enemy || Level.bHasPlayerBase;
	if (bHasBase && GoalDistance(Unit.Cell(), OtherBase) != INDEX_NONE)
	{
		return OtherBase;
	}

	// 全都走不到：按曼哈顿距离朝最近的目标靠（配置表「无路可达时按曼哈顿方向接近」）。
	int32 BestDistance = MAX_int32;
	const auto Consider = [&](FCell Cell)
	{
		const int32 Distance = FMath::Abs(Unit.Col - Cell.Col) + FMath::Abs(Unit.Row - Cell.Row);
		if (Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = Cell;
		}
	};
	for (const FUnit& Other : State.Units)
	{
		if (Other.Side == OtherSide)
		{
			Consider(Other.Cell());
		}
	}
	if (bHasBase)
	{
		Consider(OtherBase);
	}
	return Best;
}

bool FBattle::WillTideSoon(FCell Cell) const
{
	if (Level.Mechanic != EMechanic::Tide || State.bTideHigh)
	{
		return false;
	}
	const int32 Left = Rules.TideInterval - State.Tick % Rules.TideInterval;
	const int32 Mid = State.Rows / 2;
	return Left <= Rules.AiTideAvoidTicks && (Cell.Row == Mid - 1 || Cell.Row == Mid) && TerrainAt(Cell) == ETerrain::None;
}

TOptional<FCell> FBattle::BestEnemyMove(const FUnit& Unit, FCell Goal)
{
	struct FOption
	{
		FCell Cell;
		int32 Score;
	};
	const bool bSmart = Level.AiTier >= TierMid || Unit.Side == ESide::Player;
	const bool bSeekMerge = Level.AiTier >= TierHigh || Unit.Side == ESide::Player;
	TArray<FOption> Options;
	// 配置表的移动力敌我通用：一次行动可以走到移动力范围内的任意空格（demo 只走 1 格）。
	for (const FMoveOption& Reachable : GetMovable(Unit))
	{
		if (Reachable.bMerge)
		{
			continue;
		}
		const FCell Cell = Reachable.Cell;
		const int32 Distance = GoalDistance(Cell, Goal);
		const int32 Manhattan = FMath::Abs(Cell.Col - Goal.Col) + FMath::Abs(Cell.Row - Goal.Row);
		// 走不到的格子一律排在走得到的后面，彼此之间按曼哈顿距离比较。
		int32 Score = Distance == INDEX_NONE ? -(1000 + Manhattan) * Rules.AiProgressWeight : -Distance * Rules.AiProgressWeight;

		bool bCountered = false;
		bool bPartner = false;
		for (const FUnit& Other : State.Units)
		{
			if (Other.Id == Unit.Id || FMath::Abs(Cell.Col - Other.Col) + FMath::Abs(Cell.Row - Other.Row) != 1)
			{
				continue;
			}
			bCountered = bCountered || (Other.Side != Unit.Side && Rules.Elements[(int32)Other.Element].Beats == Unit.Element);
			bPartner = bPartner || CanMerge(Unit, Other);
		}
		// 只扣一次，而且比走近一格的分小：避开被克的站位，但不会因此不敢上前。
		if (bSmart && bCountered)
		{
			Score -= Rules.AiMoveCounteredPenalty;
		}
		if (bSeekMerge && bPartner)
		{
			Score += Rules.AiMoveMergeBonus;
		}
		if (bSmart)
		{
			const FTerrainStats& Terrain = Rules.Terrains[(int32)TerrainAt(Cell)];
			if (Terrain.BoostElement == Unit.Element)
			{
				Score += Rules.AiTerrainBonus;
			}
			if (Terrain.WeakElement == Unit.Element)
			{
				Score -= Rules.AiTerrainBonus;
			}
			if (Terrain.DamageTakenMult < 1.0 || Terrain.DodgeChance > 0.0)
			{
				Score += Rules.AiCoverBonus;
			}
			if (!Unit.bBoss && WillTideSoon(Cell))
			{
				Score -= Rules.AiTideAvoidPenalty;
			}
		}
		Options.Add(FOption{ Cell, Score });
	}
	if (Options.Num() == 0)
	{
		return TOptional<FCell>();
	}
	int32 BestScore = MIN_int32;
	for (const FOption& Option : Options)
	{
		BestScore = FMath::Max(BestScore, Option.Score);
	}
	TArray<FCell> Best;
	for (const FOption& Option : Options)
	{
		if (Option.Score == BestScore)
		{
			Best.Add(Option.Cell);
		}
	}
	return Best[Stream(ERandomStream::AiTie).RandHelper(Best.Num())];
}

int32 FBattle::GoalDistance(FCell From, FCell Goal) const
{
	if (!IsAnyBaseCell(Goal))
	{
		return BfsDistance(From, Goal);
	}
	const int32 EdgeCol = Goal.Col < 0 ? 0 : State.Cols - 1;
	int32 Best = INDEX_NONE;
	for (int32 Row = Goal.Row - 1; Row <= Goal.Row + 1; ++Row)
	{
		const FCell Front{ EdgeCol, Row };
		if (!InBounds(Front) || IsBlocked(Front))
		{
			continue;
		}
		const int32 Distance = BfsDistance(From, Front);
		if (Distance != INDEX_NONE && (Best == INDEX_NONE || Distance < Best))
		{
			Best = Distance;
		}
	}
	return Best;
}

int32 FBattle::BfsDistance(FCell From, FCell To) const
{
	if (From == To)
	{
		return 0;
	}
	TArray<FCell> Queue;
	TArray<int32> Depth;
	Queue.Add(From);
	Depth.Add(0);
	TBitArray<> Seen(false, State.Cols * State.Rows);
	if (InBounds(From))
	{
		Seen[CellIndex(From)] = true;
	}
	for (int32 Head = 0; Head < Queue.Num(); ++Head)
	{
		for (const FCell& Dir : CatRules::Dirs)
		{
			const FCell Cell{ Queue[Head].Col + Dir.Col, Queue[Head].Row + Dir.Row };
			if (Cell == To)
			{
				return Depth[Head] + 1;
			}
			if (!InBounds(Cell) || IsBlocked(Cell) || UnitAt(Cell) || Seen[CellIndex(Cell)])
			{
				continue;
			}
			Seen[CellIndex(Cell)] = true;
			Queue.Add(Cell);
			Depth.Add(Depth[Head] + 1);
		}
	}
	return INDEX_NONE;
}

void FBattle::RunBot()
{
	// 验证用的我方机器人：用同一套打分，不是玩家水平的上限。不用卡、不换猫。
	if (State.PlayerBelt.Num() > 0)
	{
		const TArray<FCell> Spots = GetDeploySpots(ESide::Player);
		if (Spots.Num() > 0)
		{
			FBattleCommand Deploy;
			Deploy.Type = EBattleCommand::Deploy;
			Deploy.A = Spots.Last();
			Apply(Deploy);
		}
	}
	if (Level.bHasPlayerBase && State.Fish >= Rules.UpgradeCost)
	{
		FBattleCommand Upgrade;
		Upgrade.Type = EBattleCommand::UpgradeBase;
		Apply(Upgrade);
	}

	TArray<int32> Ids;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side == ESide::Player && Unit.Atb >= Rules.AtbFull)
		{
			Ids.Add(Unit.Id);
		}
	}
	for (int32 Id : Ids)
	{
		const FUnit* Unit = FindUnit(Id);
		if (!Unit || State.Result != EBattleResult::Ongoing)
		{
			continue;
		}
		FBattleCommand Command;
		Command.A = Unit->Cell();
		const TArray<FAttackTarget> Targets = GetAttackTargets(*Unit);
		if (Targets.Num() > 0)
		{
			Command.Type = EBattleCommand::Attack;
			Command.B = ChooseTarget(*Unit, Targets).Cell;
			Apply(Command);
			continue;
		}
		TOptional<FCell> Merge;
		for (const FMoveOption& Option : GetMovable(*Unit))
		{
			if (Option.bMerge)
			{
				Merge = Option.Cell;
				break;
			}
		}
		if (Merge.IsSet())
		{
			Command.Type = EBattleCommand::Move;
			Command.B = Merge.GetValue();
			Apply(Command);
			continue;
		}
		// 一半去打大本营，一半追敌人
		const TOptional<FCell> Goal = Id % 2 == 0 ? TOptional<FCell>(State.EnemyBaseCell) : ChooseEnemyGoal(*Unit);
		const TOptional<FCell> Next = Goal.IsSet() ? BestEnemyMove(*Unit, Goal.GetValue()) : TOptional<FCell>();
		if (Next.IsSet())
		{
			Command.Type = EBattleCommand::Move;
			Command.B = Next.GetValue();
			Apply(Command);
		}
	}
}
