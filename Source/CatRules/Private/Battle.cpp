#include "Battle.h"

#include "BattleInternal.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, CatRules);

FBattle::FBattle(const FRulesConfig& InRules, const FLevelConfig& InLevel, const FBattleSetup& InSetup)
	: Rules(InRules), Level(InLevel), Setup(InSetup)
{
	State.Cols = Level.Cols;
	State.Rows = Level.Rows;
	State.Terrain.Init(ETerrain::None, Level.Cols * Level.Rows);
	State.PlayerBaseCell = FCell{ -1, Level.BaseRow };
	State.EnemyBaseCell = FCell{ Level.Cols, Level.BaseRow };
	State.PlayerBaseHp = State.PlayerBaseMaxHp = Level.PlayerBase.Hp;
	State.PlayerBaseAtk = Level.PlayerBase.Atk;
	State.EnemyBaseHp = State.EnemyBaseMaxHp = Level.EnemyBase.Hp;
	State.EnemyBaseAtk = Level.EnemyBase.Atk;
	State.BaseSpeed = Rules.BaseSpeed;
	State.PlayerPool = Level.PlayerPool;
	State.EnemyPool = Level.EnemyPool;
	State.CardUses = Setup.CardUses;
	State.EnemyCardUses = Rules.EnemyCardUses;
	State.bEnemyPaused = Level.GuideAction != EGuideAction::None;
	for (int32 Index = 0; Index < (int32)ERandomStream::Count; ++Index)
	{
		State.Streams[Index].Initialize(Setup.Seed + Index * 7919);
	}
	for (const FLevelTerrain& Item : Level.Terrains)
	{
		if (InBounds(Item.Cell))
		{
			State.Terrain[CellIndex(Item.Cell)] = Item.Terrain;
		}
	}

	FBattleEvent Started;
	Started.Type = EBattleEvent::Started;
	Emit(Started);

	PlaceInitialUnits();
	for (int32 Index = 0; Index < Level.PlayerBeltPreset; ++Index)
	{
		TryRefillBelt(ESide::Player);
	}
	for (int32 Index = 0; Index < Level.EnemyBeltPreset; ++Index)
	{
		TryRefillBelt(ESide::Enemy);
	}
}

bool FBattle::InBounds(FCell Cell) const
{
	return Cell.Col >= 0 && Cell.Col < State.Cols && Cell.Row >= 0 && Cell.Row < State.Rows;
}

int32 FBattle::CellIndex(FCell Cell) const
{
	return Cell.Row * State.Cols + Cell.Col;
}

ETerrain FBattle::TerrainAt(FCell Cell) const
{
	return InBounds(Cell) ? State.Terrain[CellIndex(Cell)] : ETerrain::None;
}

bool FBattle::IsBlocked(FCell Cell) const
{
	return !Rules.Terrains[(int32)TerrainAt(Cell)].bPassable;
}

bool FBattle::IsBaseCell(FCell Cell, ESide Side) const
{
	return Side == ESide::Enemy ? Cell == State.EnemyBaseCell : (Level.bHasPlayerBase && Cell == State.PlayerBaseCell);
}

bool FBattle::IsAnyBaseCell(FCell Cell) const
{
	return IsBaseCell(Cell, ESide::Player) || IsBaseCell(Cell, ESide::Enemy);
}

bool FBattle::InTide(FCell Cell) const
{
	return State.bTideHigh && State.TideCells.Contains(Cell);
}

const FUnit* FBattle::FindUnit(int32 UnitId) const
{
	return State.Units.FindByPredicate([UnitId](const FUnit& Unit) { return Unit.Id == UnitId; });
}

FUnit* FBattle::FindUnitMutable(int32 UnitId)
{
	return State.Units.FindByPredicate([UnitId](const FUnit& Unit) { return Unit.Id == UnitId; });
}

const FUnit* FBattle::UnitAt(FCell Cell) const
{
	return State.Units.FindByPredicate([Cell](const FUnit& Unit) { return Unit.Cell() == Cell; });
}

bool FBattle::CanMerge(const FUnit& A, const FUnit& B) const
{
	// 照 demo：同方、同元素、同等级就能合，精英和普通也能合（2026-11-19 试玩反馈 Bug 1）
	if (A.Id == B.Id || A.Side != B.Side || A.Element != B.Element || A.Level != B.Level || A.bBoss || B.bBoss)
	{
		return false;
	}
	return A.Level < (int32)UE_ARRAY_COUNT(Rules.Units);
}

TArray<FCell> FBattle::GetBaseAttackCells(ESide BaseSide) const
{
	TArray<FCell> Cells;
	const int32 EdgeCol = BaseSide == ESide::Player ? 0 : State.Cols - 1;
	for (int32 Row = 0; Row < State.Rows; ++Row)
	{
		const FCell Cell{ EdgeCol, Row };
		if (CanHitBase(Cell, BaseSide) && !IsBlocked(Cell))
		{
			Cells.Add(Cell);
		}
	}
	return Cells;
}

bool FBattle::CanHitBase(FCell From, ESide BaseSide) const
{
	const FCell Base = BaseSide == ESide::Player ? State.PlayerBaseCell : State.EnemyBaseCell;
	const int32 EdgeCol = BaseSide == ESide::Player ? 0 : State.Cols - 1;
	return IsBaseCell(Base, BaseSide) && From.Col == EdgeCol && FMath::Abs(From.Row - Base.Row) <= 1;
}

void FBattle::Emit(const FBattleEvent& Event)
{
	FBattleEvent& Added = Events.Add_GetRef(Event);
	Added.Tick = State.Tick;
}

void FBattle::ApplyLevelStats(FUnit& Unit) const
{
	const FUnitStats& Stats = Unit.bElite ? Rules.EliteUnits[Unit.Level - 1] : Rules.Units[Unit.Level - 1];
	const bool bPlayer = Unit.Side == ESide::Player;
	Unit.Atk = CatRules::JsRound(Stats.Atk * Rules.Elements[(int32)Unit.Element].AtkCoef) + (bPlayer ? Setup.BuffAtk : 0);
	Unit.MaxHp = Unit.Hp = Stats.Hp + (bPlayer ? Setup.BuffHp : 0);
	Unit.Move = Stats.Move;
}

FUnit FBattle::MakeUnit(ESide Side, EElement Element, int32 UnitLevel, bool bElite, FCell Cell)
{
	FUnit Unit;
	Unit.Id = State.NextUnitId++;
	Unit.Side = Side;
	Unit.Element = Element;
	Unit.Level = UnitLevel;
	Unit.bElite = bElite;
	Unit.Col = Cell.Col;
	Unit.Row = Cell.Row;
	Unit.Speed = Rules.Elements[(int32)Element].Speed + (Side == ESide::Player ? Setup.BuffSpeed : 0);
	ApplyLevelStats(Unit);
	return Unit;
}

EElement FBattle::RandomElement(ERandomStream Which)
{
	return (EElement)Stream(Which).RandHelper(3);
}

EElement FBattle::RandomEnemyElement()
{
	if (Stream(ERandomStream::EnemyElement).FRand() < Rules.EnemyChapterElementChance)
	{
		return Setup.ChapterElement;
	}
	return RandomElement(ERandomStream::EnemyElement);
}

void FBattle::PlaceInitialUnits()
{
	TArray<FLevelUnit> PlayerList = Level.PlayerUnits;
	for (int32 Index = 0; Index < Level.PlayerRandom; ++Index)
	{
		PlayerList.Add(FLevelUnit{ RandomElement(ERandomStream::PlayerElement), 1 });
	}
	const int32 MaxCol = FMath::Max(0, State.Cols / 2 - 1);
	int32 Next = 0;
	for (int32 Col = 0; Col <= MaxCol && Next < PlayerList.Num(); ++Col)
	{
		for (int32 Row = 0; Row < State.Rows && Next < PlayerList.Num(); ++Row)
		{
			const FCell Cell{ Col, Row };
			if (IsAnyBaseCell(Cell) || IsBlocked(Cell) || UnitAt(Cell))
			{
				continue;
			}
			FUnit Unit = MakeUnit(ESide::Player, PlayerList[Next].Element, PlayerList[Next].Level, false, Cell);
			if (Level.bStartFull)
			{
				Unit.Atb = Rules.AtbFull;
			}
			State.Units.Add(Unit);
			++Next;
		}
	}

	// 敌人围绕敌方大本营摆放，Boss 占第一个位置。
	static const FCell Offsets[] = {
		{ -1, 0 }, { -1, -1 }, { -1, 1 }, { -2, 0 }, { -2, -1 }, { -2, 1 }, { -1, -2 }, { -1, 2 },
		{ -3, 0 }, { -2, -2 }, { -2, 2 }, { -1, -3 }, { -1, 3 }, { -3, -1 }, { -3, 1 }
	};
	TArray<FLevelUnit> EnemyList = Level.EnemyUnits;
	for (int32 Index = 0; Index < Level.EnemyRandom; ++Index)
	{
		EnemyList.Add(FLevelUnit{ RandomEnemyElement(), 1 });
	}
	const auto CanPlaceEnemy = [this](FCell Cell)
	{
		return InBounds(Cell) && !IsBlocked(Cell) && !IsAnyBaseCell(Cell) && !UnitAt(Cell);
	};
	const FCell BaseCell = State.EnemyBaseCell;
	bool bBossPlaced = !Level.Boss.IsSet();
	Next = 0;
	for (const FCell& Offset : Offsets)
	{
		const FCell Cell{ BaseCell.Col + Offset.Col, BaseCell.Row + Offset.Row };
		if (!CanPlaceEnemy(Cell))
		{
			continue;
		}
		if (!bBossPlaced)
		{
			const FBossStats& Boss = Level.Boss.GetValue();
			FUnit Unit = MakeUnit(ESide::Enemy, Boss.Element, 1, false, Cell);
			Unit.Level = (int32)UE_ARRAY_COUNT(Rules.Units);
			Unit.bBoss = true;
			Unit.Atk = Boss.Atk;
			Unit.MaxHp = Unit.Hp = Boss.Hp;
			Unit.Move = Boss.Move;
			State.Units.Add(Unit);
			bBossPlaced = true;
			continue;
		}
		if (Next >= EnemyList.Num())
		{
			break;
		}
		State.Units.Add(MakeUnit(ESide::Enemy, EnemyList[Next].Element, EnemyList[Next].Level, false, Cell));
		++Next;
	}
	for (int32 Guard = 0; Next < EnemyList.Num() && Guard < 200; ++Guard)
	{
		FRandomStream& Random = Stream(ERandomStream::EnemyElement);
		const FCell Cell{ BaseCell.Col - 1 - Random.RandHelper(3), Random.RandHelper(State.Rows) };
		if (CanPlaceEnemy(Cell))
		{
			State.Units.Add(MakeUnit(ESide::Enemy, EnemyList[Next].Element, EnemyList[Next].Level, false, Cell));
			++Next;
		}
	}
}

void FBattle::AddToBelt(ESide Side)
{
	const FCell OffBoard;
	FUnit Unit;
	if (Side == ESide::Player)
	{
		const EElement Element = RandomElement(ERandomStream::PlayerElement);
		const bool bElite = Setup.UnlockedElites.Contains(Element) && Stream(ERandomStream::EliteEvolve).FRand() < Rules.EliteEvolveChance;
		Unit = MakeUnit(ESide::Player, Element, 1, bElite, OffBoard);
		State.PlayerBelt.Add(Unit);
	}
	else
	{
		Unit = MakeUnit(ESide::Enemy, RandomEnemyElement(), 1, false, OffBoard);
		State.EnemyBelt.Add(Unit);
	}
	FBattleEvent Event;
	Event.Type = EBattleEvent::BeltAdded;
	Event.Side = Side;
	Event.UnitId = Unit.Id;
	Event.Element = Unit.Element;
	Event.Level = Unit.Level;
	Emit(Event);
}

void FBattle::TryRefillBelt(ESide Side)
{
	int32& Pool = Side == ESide::Player ? State.PlayerPool : State.EnemyPool;
	const TArray<FUnit>& Belt = Side == ESide::Player ? State.PlayerBelt : State.EnemyBelt;
	if (Pool != 0 && Belt.Num() < Rules.BeltCapacity)
	{
		AddToBelt(Side);
		if (Pool > 0)
		{
			--Pool;
		}
	}
}

bool FBattle::CanAdvance() const
{
	if (State.Result != EBattleResult::Ongoing)
	{
		return false;
	}
	if (State.bPauseOnPlayerFull)
	{
		for (const FUnit& Unit : State.Units)
		{
			if (Unit.Side == ESide::Player && Unit.Atb >= Rules.AtbFull && (GetMovable(Unit).Num() > 0 || GetAttackTargets(Unit).Num() > 0))
			{
				return false;
			}
		}
	}
	return true;
}

void FBattle::Step()
{
	if (!CanAdvance())
	{
		return;
	}
	++State.Tick;

	if (Level.PlayerBeltInterval > 0 && State.Tick % Level.PlayerBeltInterval == 0)
	{
		TryRefillBelt(ESide::Player);
	}
	if (!State.bEnemyPaused)
	{
		if (Level.EnemyBeltInterval > 0 && State.Tick % Level.EnemyBeltInterval == 0)
		{
			TryRefillBelt(ESide::Enemy);
		}
		if (State.EnemyBelt.Num() > 0 && State.Tick % Rules.EnemyDeployInterval == 0)
		{
			EnemyDeploy();
		}
		if (State.Tick % Rules.EnemyCardInterval == 0)
		{
			EnemyUseCard();
		}
	}
	TickMechanics();

	for (FUnit& Unit : State.Units)
	{
		if (State.bEnemyPaused && Unit.Side == ESide::Enemy)
		{
			continue;
		}
		Unit.Atb += Unit.Speed;
		if (Unit.Side == ESide::Player)
		{
			Unit.Atb = FMath::Min(Unit.Atb, Rules.AtbFull);
		}
	}

	if (!State.bEnemyPaused)
	{
		LockIntents();
		ActEnemies();
	}
	if (State.bAutoAttack && State.Result == EBattleResult::Ongoing)
	{
		AutoAttackPlayers();
	}
	if (State.Result == EBattleResult::Ongoing)
	{
		TickBases();
	}
	if (State.Result == EBattleResult::Ongoing)
	{
		CheckEnd();
	}
}

void FBattle::TickMechanics()
{
	if (Level.Mechanic != EMechanic::Tide || State.Tick % Rules.TideInterval != 0)
	{
		return;
	}
	State.bTideHigh = !State.bTideHigh;
	State.TideCells.Reset();
	if (State.bTideHigh)
	{
		const int32 Mid = State.Rows / 2;
		for (int32 Col = 0; Col < State.Cols; ++Col)
		{
			for (int32 Row = Mid - 1; Row <= Mid; ++Row)
			{
				const FCell Cell{ Col, Row };
				if (InBounds(Cell) && !IsAnyBaseCell(Cell) && TerrainAt(Cell) == ETerrain::None)
				{
					State.TideCells.Add(Cell);
				}
			}
		}
	}
	FBattleEvent Event;
	Event.Type = EBattleEvent::TideChanged;
	Event.Value = State.bTideHigh ? 1 : 0;
	Emit(Event);
}

void FBattle::ActEnemies()
{
	TArray<int32> Ids;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side == ESide::Enemy)
		{
			Ids.Add(Unit.Id);
		}
	}
	for (int32 Id : Ids)
	{
		FUnit* Unit = FindUnitMutable(Id);
		if (Unit && Unit->Atb >= Rules.AtbFull)
		{
			Unit->Atb = 0;
			EnemyAct(Id);
			if (State.Result != EBattleResult::Ongoing)
			{
				return;
			}
		}
	}
}

void FBattle::AutoAttackPlayers()
{
	TArray<int32> Ids;
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side == ESide::Player)
		{
			Ids.Add(Unit.Id);
		}
	}
	for (int32 Id : Ids)
	{
		FUnit* Unit = FindUnitMutable(Id);
		if (!Unit || Unit->Atb < Rules.AtbFull)
		{
			continue;
		}
		const TArray<FAttackTarget> Targets = GetAttackTargets(*Unit);
		if (Targets.Num() > 0)
		{
			Unit->Atb = 0;
			DoAttack(Id, ChooseTarget(*Unit, Targets));
			CheckEnd();
			if (State.Result != EBattleResult::Ongoing)
			{
				return;
			}
		}
	}
}

void FBattle::TickBases()
{
	if (Level.bHasPlayerBase)
	{
		State.PlayerBaseAtb = FMath::Min(State.PlayerBaseAtb + State.BaseSpeed, Rules.AtbFull);
		if (State.PlayerBaseAtb >= Rules.AtbFull && BaseFire(ESide::Player))
		{
			State.PlayerBaseAtb = 0;
		}
	}
	if (State.Result == EBattleResult::Ongoing && !State.bEnemyPaused && State.EnemyBaseHp > 0)
	{
		State.EnemyBaseAtb = FMath::Min(State.EnemyBaseAtb + State.BaseSpeed, Rules.AtbFull);
		if (State.EnemyBaseAtb >= Rules.AtbFull && BaseFire(ESide::Enemy))
		{
			State.EnemyBaseAtb = 0;
		}
	}
}

bool FBattle::BaseFire(ESide Side)
{
	const FCell BaseCell = Side == ESide::Player ? State.PlayerBaseCell : State.EnemyBaseCell;
	const int32 Range = Side == ESide::Player ? Level.PlayerBase.Range : Level.EnemyBase.Range;
	const int32 Atk = Side == ESide::Player ? State.PlayerBaseAtk : State.EnemyBaseAtk;
	FUnit* Best = nullptr;
	int32 BestDistance = MAX_int32;
	for (FUnit& Unit : State.Units)
	{
		if (Unit.Side == Side)
		{
			continue;
		}
		// 射程 1 正好覆盖相连的三格：斜对的两格也算 1。正对的格子优先。
		const int32 DeltaCol = FMath::Abs(Unit.Col - BaseCell.Col);
		const int32 DeltaRow = FMath::Abs(Unit.Row - BaseCell.Row);
		const int32 Distance = DeltaCol + DeltaRow;
		if (FMath::Max(DeltaCol, DeltaRow) <= Range && Distance < BestDistance)
		{
			BestDistance = Distance;
			Best = &Unit;
		}
	}
	if (!Best)
	{
		return false;
	}
	Best->Hp -= Atk;
	const int32 TargetId = Best->Id;
	const bool bDead = Best->Hp <= 0;
	FBattleEvent Event;
	Event.Type = EBattleEvent::BaseFired;
	Event.Side = Side;
	Event.TargetId = TargetId;
	Event.Value = Atk;
	Emit(Event);
	if (bDead)
	{
		OnUnitDeath(TargetId);
	}
	CheckEnd();
	return true;
}

int32 FBattle::CalcDamage(const FRulesConfig& Rules, int32 Atk, EElement AttElement, ETerrain AttTerrain, EElement DefElement, ETerrain DefTerrain, bool bExpectDodge)
{
	double Mult = 1.0;
	if (Rules.Elements[(int32)AttElement].Beats == DefElement)
	{
		Mult *= Rules.CounterMult;
	}
	else if (Rules.Elements[(int32)DefElement].Beats == AttElement)
	{
		Mult *= Rules.CounteredMult;
	}
	const FTerrainStats& Under = Rules.Terrains[(int32)AttTerrain];
	if (Under.BoostElement == AttElement)
	{
		Mult *= Under.BoostMult;
	}
	if (Under.WeakElement == AttElement)
	{
		Mult *= Under.WeakMult;
	}
	const FTerrainStats& Cover = Rules.Terrains[(int32)DefTerrain];
	Mult *= Cover.DamageTakenMult;
	if (bExpectDodge)
	{
		Mult *= 1.0 - Cover.DodgeChance;
	}
	return FMath::Max(1, CatRules::JsRound(Atk * Mult));
}

void FBattle::DoAttack(int32 AttackerId, const FAttackTarget& Target)
{
	const FUnit* Attacker = FindUnit(AttackerId);
	if (!Attacker || UnitFrozen(*Attacker))
	{
		return;
	}
	FBattleEvent Event;
	Event.Side = Attacker->Side;
	Event.UnitId = AttackerId;
	Event.A = Attacker->Cell();
	Event.B = Target.Cell;
	if (Target.UnitId == INDEX_NONE)
	{
		int32& Hp = Attacker->Side == ESide::Player ? State.EnemyBaseHp : State.PlayerBaseHp;
		Hp -= Attacker->Atk;
		Event.Type = EBattleEvent::BaseHit;
		Event.Value = Attacker->Atk;
		Emit(Event);
		return;
	}
	FUnit* Defender = FindUnitMutable(Target.UnitId);
	if (!Defender)
	{
		return;
	}
	Event.TargetId = Defender->Id;
	const ETerrain DefTerrain = TerrainAt(Defender->Cell());
	if (Stream(ERandomStream::Dodge).FRand() < Rules.Terrains[(int32)DefTerrain].DodgeChance)
	{
		Event.Type = EBattleEvent::Dodged;
		Emit(Event);
		return;
	}
	const int32 Damage = CalcDamage(Rules, Attacker->Atk, Attacker->Element, TerrainAt(Attacker->Cell()), Defender->Element, DefTerrain, false);
	Defender->Hp -= Damage;
	const bool bDead = Defender->Hp <= 0;
	const int32 DefenderId = Defender->Id;
	Event.Type = EBattleEvent::UnitHit;
	Event.Value = Damage;
	Emit(Event);
	if (bDead)
	{
		OnUnitDeath(DefenderId);
	}
}

void FBattle::OnUnitDeath(int32 UnitId)
{
	const FUnit* Unit = FindUnit(UnitId);
	if (!Unit)
	{
		return;
	}
	const ESide Side = Unit->Side;
	const int32 UnitLevel = Unit->Level;
	FBattleEvent Died;
	Died.Type = EBattleEvent::UnitDied;
	Died.Side = Side;
	Died.UnitId = UnitId;
	Died.Element = Unit->Element;
	Died.Level = UnitLevel;
	Died.A = Unit->Cell();
	Emit(Died);
	State.Units.RemoveAll([UnitId](const FUnit& Item) { return Item.Id == UnitId; });

	if (Side == ESide::Player)
	{
		++State.PlayerLost;
		return;
	}
	++State.Kills[FMath::Clamp(UnitLevel, 1, 3) - 1];
	const bool bForced = Level.bFirstKillDrop && !State.bFirstKillDropped;
	State.bFirstKillDropped = true;
	if (bForced || Stream(ERandomStream::FishDrop).FRand() < Rules.DropRate[UnitLevel - 1])
	{
		++State.Fish;
		FBattleEvent Dropped;
		Dropped.Type = EBattleEvent::FishDropped;
		Dropped.A = Died.A;
		Dropped.Value = State.Fish;
		Emit(Dropped);
	}
}

void FBattle::DoMerge(int32 MoverId, int32 TargetId)
{
	FUnit* Target = FindUnitMutable(TargetId);
	const FUnit* Mover = FindUnit(MoverId);
	if (!Target || !Mover)
	{
		return;
	}
	FBattleEvent Event;
	Event.Type = EBattleEvent::Merged;
	Event.Side = Target->Side;
	Event.UnitId = MoverId;
	Event.TargetId = TargetId;
	Event.A = Mover->Cell();
	Event.B = Target->Cell();
	Target->Level += 1;
	// 两只里有一只是精英，合出来就是精英；表里没有更高级的精英时合成普通的
	Target->bElite = (Target->bElite || Mover->bElite) && Target->Level <= (int32)UE_ARRAY_COUNT(Rules.EliteUnits);
	ApplyLevelStats(*Target);
	Event.Level = Target->Level;
	Event.Element = Target->Element;
	Emit(Event);
	State.Units.RemoveAll([MoverId](const FUnit& Item) { return Item.Id == MoverId; });
}

void FBattle::CheckEnd()
{
	if (State.Result != EBattleResult::Ongoing)
	{
		return;
	}
	const bool bBossAlive = State.Units.ContainsByPredicate([](const FUnit& Unit) { return Unit.bBoss; });
	if (State.EnemyBaseHp <= 0 && !bBossAlive)
	{
		Finish(EBattleResult::Win);
		return;
	}
	if (Level.bHasPlayerBase && State.PlayerBaseHp <= 0)
	{
		Finish(EBattleResult::Lose);
		return;
	}
	const bool bAnyPlayer = State.Units.ContainsByPredicate([](const FUnit& Unit) { return Unit.Side == ESide::Player; });
	if (!bAnyPlayer && State.PlayerBelt.Num() == 0 && State.PlayerPool == 0)
	{
		Finish(EBattleResult::Lose);
	}
}

void FBattle::Finish(EBattleResult Result)
{
	State.Result = Result;
	State.Stars = 0;
	if (Result == EBattleResult::Win)
	{
		if (Level.bHasPlayerBase)
		{
			const double Ratio = (double)State.PlayerBaseHp / State.PlayerBaseMaxHp;
			State.Stars = Ratio >= Rules.StarHpRatio3 ? 3 : (Ratio >= Rules.StarHpRatio2 ? 2 : 1);
		}
		else
		{
			State.Stars = State.PlayerLost == 0 ? 3 : (State.PlayerLost <= Rules.StarLostUnits2 ? 2 : 1);
		}
	}
	FBattleEvent Event;
	Event.Type = EBattleEvent::Ended;
	Event.Value = State.Stars;
	Event.Side = Result == EBattleResult::Win ? ESide::Player : ESide::Enemy;
	Emit(Event);
}

FBattleReward FBattle::ComputeReward(bool bFirstClear) const
{
	FBattleReward Reward;
	Reward.Base = Level.Type == ELevelType::Boss ? Rules.RewardBoss : (Level.Type == ELevelType::Elite ? Rules.RewardElite : Rules.RewardBattle);
	Reward.Mult = State.Stars > 0 ? Rules.StarMult[State.Stars - 1] : 1.0;
	Reward.BaseGold = CatRules::JsRound(Reward.Base * Reward.Mult);
	Reward.Fish = FMath::Min(Rules.FishRewardCap, State.Fish * Rules.FishReward);
	Reward.First = bFirstClear ? CatRules::JsRound(Reward.BaseGold * Rules.FirstClearRatio) : 0;
	Reward.Total = Reward.BaseGold + Reward.Fish + Reward.First;
	return Reward;
}

int32 FBattle::ComputeLoseShards() const
{
	int32 Total = 0;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Total += State.Kills[Index] * Rules.LoseShards[Index];
	}
	return Total;
}

TArray<FMoveOption> FBattle::GetMovable(const FUnit& Unit) const
{
	TArray<FMoveOption> Result;
	if (UnitFrozen(Unit))
	{
		return Result;
	}
	TArray<FCell> Visited;
	Visited.Add(Unit.Cell());
	TArray<FCell> Frontier;
	Frontier.Add(Unit.Cell());
	for (int32 Depth = 0; Depth < Unit.Move; ++Depth)
	{
		TArray<FCell> Next;
		for (const FCell& From : Frontier)
		{
			for (const FCell& Dir : CatRules::Dirs)
			{
				const FCell Cell{ From.Col + Dir.Col, From.Row + Dir.Row };
				if (!InBounds(Cell) || IsBlocked(Cell) || IsAnyBaseCell(Cell) || Visited.Contains(Cell))
				{
					continue;
				}
				if (const FUnit* Other = UnitAt(Cell))
				{
					if (CanMerge(Unit, *Other))
					{
						Result.Add(FMoveOption{ Cell, true });
						Visited.Add(Cell);
					}
					continue;
				}
				Visited.Add(Cell);
				Result.Add(FMoveOption{ Cell, false });
				Next.Add(Cell);
			}
		}
		Frontier = MoveTemp(Next);
	}
	return Result;
}

TArray<FAttackTarget> FBattle::GetAttackTargets(const FUnit& Unit) const
{
	TArray<FAttackTarget> Result;
	const ESide OtherSide = Unit.Side == ESide::Player ? ESide::Enemy : ESide::Player;
	for (const FCell& Dir : CatRules::Dirs)
	{
		const FUnit* Other = UnitAt(FCell{ Unit.Col + Dir.Col, Unit.Row + Dir.Row });
		if (Other && Other->Side != Unit.Side)
		{
			Result.Add(FAttackTarget{ Other->Cell(), Other->Id });
		}
	}
	const int32 BaseHp = OtherSide == ESide::Enemy ? State.EnemyBaseHp : State.PlayerBaseHp;
	if (BaseHp > 0 && CanHitBase(Unit.Cell(), OtherSide))
	{
		Result.Add(FAttackTarget{ OtherSide == ESide::Enemy ? State.EnemyBaseCell : State.PlayerBaseCell, INDEX_NONE });
	}
	return Result;
}

TArray<FCell> FBattle::GetDeploySpots(ESide Side) const
{
	const int32 MinCol = Side == ESide::Player ? 0 : State.Cols - 3;
	const int32 MaxCol = Side == ESide::Player ? 2 : State.Cols - 1;
	TArray<FCell> Spots;
	for (int32 Col = FMath::Max(0, MinCol); Col <= MaxCol && Col < State.Cols; ++Col)
	{
		for (int32 Row = 0; Row < State.Rows; ++Row)
		{
			const FCell Cell{ Col, Row };
			if (!IsBlocked(Cell) && !UnitAt(Cell) && !IsAnyBaseCell(Cell))
			{
				Spots.Add(Cell);
			}
		}
	}
	return Spots;
}

TArray<FCell> FBattle::GetCardTargets(ECard Card) const
{
	TArray<FCell> Cells;
	for (int32 Col = 0; Col < State.Cols; ++Col)
	{
		for (int32 Row = 0; Row < State.Rows; ++Row)
		{
			const FCell Cell{ Col, Row };
			if (IsAnyBaseCell(Cell))
			{
				continue;
			}
			if (Card == ECard::Swap)
			{
				if (Col <= Rules.SwapMaxCol)
				{
					Cells.Add(Cell);
				}
			}
			else if (TerrainAt(Cell) == ETerrain::None && !UnitAt(Cell))
			{
				Cells.Add(Cell);
			}
		}
	}
	return Cells;
}

void FBattle::ReleaseGuideIf(EGuideAction Done)
{
	if (!State.bEnemyPaused || (Level.GuideAction != Done && Done != EGuideAction::Manual))
	{
		return;
	}
	++State.GuideDone;
	if (State.GuideDone >= FMath::Max(1, Level.GuideCount) || Done == EGuideAction::Manual)
	{
		State.bEnemyPaused = false;
		FBattleEvent Event;
		Event.Type = EBattleEvent::GuideReleased;
		Emit(Event);
	}
}

void FBattle::PushHistory()
{
	History.Add(State);
}

bool FBattle::Apply(const FBattleCommand& Command, FString* OutError)
{
	FString Error;
	bool bOk = false;
	const int32 TickBefore = State.Tick;
	if (State.Result != EBattleResult::Ongoing)
	{
		Error = TEXT("这一局已经结束");
	}
	else
	{
		switch (Command.Type)
		{
		case EBattleCommand::Move: bOk = ApplyMove(Command, Error); break;
		case EBattleCommand::Attack: bOk = ApplyAttack(Command, Error); break;
		case EBattleCommand::Deploy: bOk = ApplyDeploy(Command, Error); break;
		case EBattleCommand::PlayCard: bOk = ApplyCard(Command, Error); break;
		case EBattleCommand::RedeemCat: bOk = ApplyRedeem(Command, Error); break;
		case EBattleCommand::UpgradeBase: bOk = ApplyUpgrade(Error); break;
		case EBattleCommand::Undo: bOk = ApplyUndo(Error); break;
		case EBattleCommand::ReleaseGuide: ReleaseGuideIf(EGuideAction::Manual); bOk = true; break;
		case EBattleCommand::SetAutoAttack: State.bAutoAttack = Command.bFlag; bOk = true; break;
		case EBattleCommand::SetPauseOnFull: State.bPauseOnPlayerFull = Command.bFlag; bOk = true; break;
		case EBattleCommand::SetBaseSpeed: State.BaseSpeed = Command.Value; bOk = true; break;
		case EBattleCommand::ForceWin: Finish(EBattleResult::Win); bOk = true; break;
		case EBattleCommand::ForceLose: Finish(EBattleResult::Lose); bOk = true; break;
		case EBattleCommand::GiveFish: State.Fish += Command.Value; bOk = true; break;
		}
	}
	if (bOk)
	{
		Commands.Add_GetRef(Command).Tick = TickBefore;
		CheckEnd();
	}
	if (OutError)
	{
		*OutError = Error;
	}
	return bOk;
}

bool FBattle::ApplyMove(const FBattleCommand& Command, FString& Error)
{
	const FUnit* Unit = UnitAt(Command.A);
	if (!Unit || Unit->Side != ESide::Player)
	{
		Error = TEXT("起点没有我方单位");
		return false;
	}
	if (Unit->Atb < Rules.AtbFull)
	{
		Error = TEXT("行动条没满");
		return false;
	}
	const TArray<FMoveOption> Options = GetMovable(*Unit);
	const FMoveOption* Option = Options.FindByPredicate([&Command](const FMoveOption& Item) { return Item.Cell == Command.B; });
	if (!Option)
	{
		Error = TEXT("走不到那一格");
		return false;
	}
	const bool bMerge = Option->bMerge;
	PushHistory();
	const int32 UnitId = Unit->Id;
	if (bMerge)
	{
		DoMerge(UnitId, UnitAt(Command.B)->Id);
		ReleaseGuideIf(EGuideAction::Merge);
		return true;
	}
	FUnit* Mover = FindUnitMutable(UnitId);
	Mover->Col = Command.B.Col;
	Mover->Row = Command.B.Row;
	Mover->Atb -= Rules.AtbFull;
	FBattleEvent Event;
	Event.Type = EBattleEvent::Moved;
	Event.UnitId = UnitId;
	Event.A = Command.A;
	Event.B = Command.B;
	Emit(Event);
	ReleaseGuideIf(EGuideAction::Move);
	if (State.bAutoAttack)
	{
		const TArray<FAttackTarget> Targets = GetAttackTargets(*Mover);
		if (Targets.Num() > 0)
		{
			DoAttack(UnitId, ChooseTarget(*Mover, Targets));
		}
	}
	return true;
}

bool FBattle::ApplyAttack(const FBattleCommand& Command, FString& Error)
{
	if (State.bAutoAttack)
	{
		Error = TEXT("自动攻击模式下不能手动攻击");
		return false;
	}
	const FUnit* Found = UnitAt(Command.A);
	if (!Found || Found->Side != ESide::Player)
	{
		Error = TEXT("起点没有我方单位");
		return false;
	}
	FUnit* Unit = FindUnitMutable(Found->Id);
	if (Unit->Atb < Rules.AtbFull)
	{
		Error = TEXT("行动条没满");
		return false;
	}
	const TArray<FAttackTarget> Targets = GetAttackTargets(*Unit);
	const FAttackTarget* Target = Targets.FindByPredicate([&Command](const FAttackTarget& Item) { return Item.Cell == Command.B; });
	if (!Target)
	{
		Error = TEXT("目标不在相邻格");
		return false;
	}
	const FAttackTarget Chosen = *Target;
	PushHistory();
	Unit->Atb -= Rules.AtbFull;
	DoAttack(Unit->Id, Chosen);
	ReleaseGuideIf(EGuideAction::Attack);
	return true;
}

bool FBattle::ApplyDeploy(const FBattleCommand& Command, FString& Error)
{
	if (!State.PlayerBelt.IsValidIndex(Command.Slot))
	{
		Error = TEXT("传送带这个槽位没有猫");
		return false;
	}
	if (!GetDeploySpots(ESide::Player).Contains(Command.A))
	{
		Error = TEXT("不能部署到那一格");
		return false;
	}
	PushHistory();
	FUnit Unit = State.PlayerBelt[Command.Slot];
	State.PlayerBelt.RemoveAt(Command.Slot);
	Unit.Col = Command.A.Col;
	Unit.Row = Command.A.Row;
	State.Units.Add(Unit);
	FBattleEvent Event;
	Event.Type = EBattleEvent::Deployed;
	Event.UnitId = Unit.Id;
	Event.Element = Unit.Element;
	Event.Level = Unit.Level;
	Event.A = Command.A;
	Emit(Event);
	ReleaseGuideIf(EGuideAction::Deploy);
	return true;
}

bool FBattle::ApplyCard(const FBattleCommand& Command, FString& Error)
{
	if (State.CardUses <= 0)
	{
		Error = TEXT("没有用卡次数了");
		return false;
	}
	if (!Setup.Hand.Contains(Command.Card))
	{
		Error = TEXT("手上没有这张卡");
		return false;
	}
	const TArray<FCell> Targets = GetCardTargets(Command.Card);
	if (!Targets.Contains(Command.A))
	{
		Error = TEXT("这一格不能用这张卡");
		return false;
	}
	if (Command.Card == ECard::Swap)
	{
		if (!Targets.Contains(Command.B) || Command.A == Command.B)
		{
			Error = TEXT("交换的第二格不合法");
			return false;
		}
		PushHistory();
		ETerrain& TerrainA = State.Terrain[CellIndex(Command.A)];
		ETerrain& TerrainB = State.Terrain[CellIndex(Command.B)];
		Swap(TerrainA, TerrainB);
		const FUnit* UnitA = UnitAt(Command.A);
		const FUnit* UnitB = UnitAt(Command.B);
		const int32 IdA = UnitA ? UnitA->Id : INDEX_NONE;
		const int32 IdB = UnitB ? UnitB->Id : INDEX_NONE;
		if (FUnit* Unit = FindUnitMutable(IdA))
		{
			Unit->Col = Command.B.Col;
			Unit->Row = Command.B.Row;
		}
		if (FUnit* Unit = FindUnitMutable(IdB))
		{
			Unit->Col = Command.A.Col;
			Unit->Row = Command.A.Row;
		}
		FBattleEvent Event;
		Event.Type = EBattleEvent::CellsSwapped;
		Event.A = Command.A;
		Event.B = Command.B;
		Emit(Event);
	}
	else
	{
		PushHistory();
		const ETerrain Terrain = CatRules::CardTerrain(Command.Card);
		State.Terrain[CellIndex(Command.A)] = Terrain;
		FBattleEvent Event;
		Event.Type = EBattleEvent::TerrainChanged;
		Event.A = Command.A;
		Event.Terrain = Terrain;
		Emit(Event);
	}
	--State.CardUses;
	ReleaseGuideIf(EGuideAction::Card);
	return true;
}

bool FBattle::ApplyRedeem(const FBattleCommand& Command, FString& Error)
{
	const int32 Cost = Command.bFlag ? Rules.EliteCatCost : Rules.CatCost;
	if (State.Fish < Cost)
	{
		Error = TEXT("魔法石不够");
		return false;
	}
	if (Command.Element == EElement::Hero || Command.Element == EElement::Count)
	{
		Error = TEXT("只能换火、风、水猫");
		return false;
	}
	if (Command.bFlag && !Setup.UnlockedElites.Contains(Command.Element))
	{
		Error = TEXT("这种精英猫还没解锁");
		return false;
	}
	PushHistory();
	State.Fish -= Cost;
	const FUnit Unit = MakeUnit(ESide::Player, Command.Element, 1, Command.bFlag, FCell());
	State.PlayerBelt.Add(Unit);
	FBattleEvent Spent;
	Spent.Type = EBattleEvent::FishSpent;
	Spent.Value = Cost;
	Emit(Spent);
	FBattleEvent Added;
	Added.Type = EBattleEvent::BeltAdded;
	Added.UnitId = Unit.Id;
	Added.Element = Unit.Element;
	Added.Level = Unit.Level;
	Emit(Added);
	return true;
}

bool FBattle::ApplyUpgrade(FString& Error)
{
	if (!Level.bHasPlayerBase)
	{
		Error = TEXT("这一关没有我方大本营");
		return false;
	}
	if (State.Fish < Rules.UpgradeCost)
	{
		Error = TEXT("魔法石不够");
		return false;
	}
	PushHistory();
	State.Fish -= Rules.UpgradeCost;
	State.PlayerBaseLevel += 1;
	State.PlayerBaseMaxHp += Rules.UpgradeHp;
	State.PlayerBaseHp += Rules.UpgradeHp;
	State.PlayerBaseAtk += Rules.UpgradeAtk;
	FBattleEvent Event;
	Event.Type = EBattleEvent::BaseUpgraded;
	Event.Value = State.PlayerBaseLevel;
	Emit(Event);
	return true;
}

bool FBattle::ApplyUndo(FString& Error)
{
	if (History.Num() == 0)
	{
		Error = TEXT("没有可撤回的操作");
		return false;
	}
	State = History.Pop();
	FBattleEvent Event;
	Event.Type = EBattleEvent::Undone;
	Emit(Event);
	return true;
}
