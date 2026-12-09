#include "Battle/BattleData.h"

#include "Battle/BattleRows.h"
#include "Engine/DataTable.h"

DEFINE_LOG_CATEGORY(LogCat);

namespace
{
	template <typename RowType>
	bool ForEachRow(const TCHAR* TableName, FString& OutError, TFunctionRef<bool(FName, const RowType&)> Visit)
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/DT_%s.DT_%s"), TableName, TableName);
		const UDataTable* Table = LoadObject<UDataTable>(nullptr, *Path);
		if (!Table)
		{
			OutError = FString::Printf(TEXT("读不到数据表 %s"), *Path);
			return false;
		}
		for (const FName& Name : Table->GetRowNames())
		{
			const RowType* Row = Table->FindRow<RowType>(Name, TEXT("BattleData"));
			if (!Row || !Visit(Name, *Row))
			{
				if (OutError.IsEmpty())
				{
					OutError = FString::Printf(TEXT("%s 的 %s 行有问题"), TableName, *Name.ToString());
				}
				return false;
			}
		}
		return true;
	}

	TOptional<ETerrain> ParseTerrain(const FString& Name)
	{
		if (Name == TEXT("water")) return ETerrain::Water;
		if (Name == TEXT("lava")) return ETerrain::Lava;
		if (Name == TEXT("high")) return ETerrain::High;
		if (Name == TEXT("grass")) return ETerrain::Grass;
		if (Name == TEXT("rift")) return ETerrain::Rift;
		return TOptional<ETerrain>();
	}

	// 空字符串表示「无」，用 Count 哨兵。
	bool ParseOptionalElement(const FString& Name, EElement& Out)
	{
		if (Name.IsEmpty())
		{
			Out = EElement::Count;
			return true;
		}
		const TOptional<EElement> Parsed = CatData::ParseElement(Name);
		Out = Parsed.Get(EElement::Count);
		return Parsed.IsSet();
	}

	bool ParseUnitList(const FString& Text, TArray<FLevelUnit>& Out)
	{
		TArray<FString> Items;
		Text.ParseIntoArray(Items, TEXT(";"));
		for (const FString& Item : Items)
		{
			TArray<FString> Parts;
			Item.ParseIntoArray(Parts, TEXT(":"));
			const TOptional<EElement> Element = Parts.Num() == 2 ? CatData::ParseElement(Parts[0]) : TOptional<EElement>();
			if (!Element.IsSet())
			{
				return false;
			}
			Out.Add(FLevelUnit{ Element.GetValue(), FCString::Atoi(*Parts[1]) });
		}
		return true;
	}

	bool ParseTerrainList(const FString& Text, TArray<FLevelTerrain>& Out)
	{
		TArray<FString> Items;
		Text.ParseIntoArray(Items, TEXT(";"));
		for (const FString& Item : Items)
		{
			TArray<FString> Parts;
			Item.ParseIntoArray(Parts, TEXT(":"));
			const TOptional<ETerrain> Terrain = Parts.Num() == 3 ? ParseTerrain(Parts[0]) : TOptional<ETerrain>();
			if (!Terrain.IsSet())
			{
				return false;
			}
			Out.Add(FLevelTerrain{ Terrain.GetValue(), FCell{ FCString::Atoi(*Parts[1]), FCString::Atoi(*Parts[2]) } });
		}
		return true;
	}

	bool ParseGuideAction(const FString& Name, EGuideAction& Out)
	{
		if (Name.IsEmpty()) Out = EGuideAction::None;
		else if (Name == TEXT("attack")) Out = EGuideAction::Attack;
		else if (Name == TEXT("move")) Out = EGuideAction::Move;
		else if (Name == TEXT("merge")) Out = EGuideAction::Merge;
		else if (Name == TEXT("deploy")) Out = EGuideAction::Deploy;
		else if (Name == TEXT("card")) Out = EGuideAction::Card;
		else if (Name == TEXT("manual")) Out = EGuideAction::Manual;
		else return false;
		return true;
	}
}

TOptional<EElement> CatData::ParseElement(const FString& Name)
{
	if (Name == TEXT("fire")) return EElement::Fire;
	if (Name == TEXT("wind")) return EElement::Wind;
	if (Name == TEXT("water")) return EElement::Water;
	if (Name == TEXT("hero")) return EElement::Hero;
	return TOptional<EElement>();
}

TOptional<ECard> CatData::ParseCard(const FString& Name)
{
	if (Name == TEXT("water")) return ECard::Water;
	if (Name == TEXT("high")) return ECard::High;
	if (Name == TEXT("lava")) return ECard::Lava;
	if (Name == TEXT("grass")) return ECard::Grass;
	if (Name == TEXT("rift")) return ECard::Rift;
	if (Name == TEXT("swap")) return ECard::Swap;
	return TOptional<ECard>();
}

bool FBattleData::Load(FString& OutError)
{
	OutError.Reset();
	Levels.Reset();
	LevelOrder.Reset();

	bool bOk = ForEachRow<FCatUnitRow>(TEXT("Units"), OutError, [this](FName Name, const FCatUnitRow& Row)
	{
		const FUnitStats Stats{ Row.Atk, Row.Hp, Row.Move };
		if (Name == TEXT("L1")) Rules.Units[0] = Stats;
		else if (Name == TEXT("L2")) Rules.Units[1] = Stats;
		else if (Name == TEXT("L3")) Rules.Units[2] = Stats;
		else if (Name == TEXT("E1")) Rules.EliteUnits[0] = Stats;
		else if (Name == TEXT("E2")) Rules.EliteUnits[1] = Stats;
		else return false;
		return true;
	});

	bOk = bOk && ForEachRow<FCatElementRow>(TEXT("Elements"), OutError, [this](FName Name, const FCatElementRow& Row)
	{
		const TOptional<EElement> Element = CatData::ParseElement(Name.ToString());
		EElement Beats = EElement::Count;
		if (!Element.IsSet() || !ParseOptionalElement(Row.Beats, Beats))
		{
			return false;
		}
		Rules.Elements[(int32)Element.GetValue()] = FElementStats{ Row.Speed, Row.AtkCoef, Beats };
		return true;
	});

	bOk = bOk && ForEachRow<FCatTerrainRow>(TEXT("Terrains"), OutError, [this](FName Name, const FCatTerrainRow& Row)
	{
		const TOptional<ETerrain> Terrain = ParseTerrain(Name.ToString());
		FTerrainStats Stats;
		if (!Terrain.IsSet() || !ParseOptionalElement(Row.BoostElement, Stats.BoostElement) || !ParseOptionalElement(Row.WeakElement, Stats.WeakElement))
		{
			return false;
		}
		Stats.bPassable = Row.Passable != 0;
		Stats.DamageTakenMult = Row.DamageTakenMult;
		Stats.DodgeChance = Row.DodgeChance;
		Stats.BoostMult = Row.BoostMult;
		Stats.WeakMult = Row.WeakMult;
		Rules.Terrains[(int32)Terrain.GetValue()] = Stats;
		return true;
	});

	TMap<FString, FBaseTier> Tiers;
	bOk = bOk && ForEachRow<FCatBaseTierRow>(TEXT("BaseTiers"), OutError, [&Tiers](FName Name, const FCatBaseTierRow& Row)
	{
		Tiers.Add(Name.ToString(), FBaseTier{ Row.Hp, Row.Atk, Row.Range, Name });
		return true;
	});

	TMap<FString, FBossStats> Bosses;
	bOk = bOk && ForEachRow<FCatBossRow>(TEXT("Bosses"), OutError, [&Bosses](FName Name, const FCatBossRow& Row)
	{
		const TOptional<EElement> Element = CatData::ParseElement(Row.Element);
		if (!Element.IsSet())
		{
			return false;
		}
		Bosses.Add(Name.ToString(), FBossStats{ Element.GetValue(), Row.Hp, Row.Atk, Row.Move });
		return true;
	});

	TMap<FName, double> Constants;
	bOk = bOk && ForEachRow<FCatConstantRow>(TEXT("Constants"), OutError, [&Constants](FName Name, const FCatConstantRow& Row)
	{
		Constants.Add(Name, Row.Value);
		return true;
	});
	if (!bOk)
	{
		return false;
	}

	const auto Number = [&Constants, &OutError](const TCHAR* Name, double& Out)
	{
		if (const double* Found = Constants.Find(Name))
		{
			Out = *Found;
		}
		else
		{
			OutError += FString::Printf(TEXT("Constants 缺 %s；"), Name);
		}
	};
	const auto Integer = [&Number](const TCHAR* Name, int32& Out)
	{
		double Value = 0;
		Number(Name, Value);
		Out = FMath::RoundToInt32(Value);
	};
	Number(TEXT("StepSeconds"), Rules.StepSeconds);
	Integer(TEXT("AtbFull"), Rules.AtbFull);
	Integer(TEXT("BaseSpeed"), Rules.BaseSpeed);
	Integer(TEXT("BeltCapacity"), Rules.BeltCapacity);
	Integer(TEXT("EnemyDeployInterval"), Rules.EnemyDeployInterval);
	Integer(TEXT("EnemyCardInterval"), Rules.EnemyCardInterval);
	Number(TEXT("EnemyCardChance"), Rules.EnemyCardChance);
	Integer(TEXT("EnemyCardUses"), Rules.EnemyCardUses);
	Integer(TEXT("BaseCardUses"), Rules.BaseCardUses);
	Number(TEXT("EnemyChapterElementChance"), Rules.EnemyChapterElementChance);
	Number(TEXT("CounterMult"), Rules.CounterMult);
	Number(TEXT("CounteredMult"), Rules.CounteredMult);
	Number(TEXT("DropRateL1"), Rules.DropRate[0]);
	Number(TEXT("DropRateL2"), Rules.DropRate[1]);
	Number(TEXT("DropRateL3"), Rules.DropRate[2]);
	Integer(TEXT("CatCost"), Rules.CatCost);
	Integer(TEXT("EliteCatCost"), Rules.EliteCatCost);
	Integer(TEXT("UpgradeCost"), Rules.UpgradeCost);
	Integer(TEXT("UpgradeHp"), Rules.UpgradeHp);
	Integer(TEXT("UpgradeAtk"), Rules.UpgradeAtk);
	Number(TEXT("EliteEvolveChance"), Rules.EliteEvolveChance);
	Integer(TEXT("TideInterval"), Rules.TideInterval);
	Integer(TEXT("SwapMaxCol"), Rules.SwapMaxCol);
	Integer(TEXT("AiKillBonus"), Rules.AiKillBonus);
	Integer(TEXT("AiCounterBonus"), Rules.AiCounterBonus);
	Integer(TEXT("AiTargetCounterBonus"), Rules.AiTargetCounterBonus);
	Integer(TEXT("AiMoveCounteredPenalty"), Rules.AiMoveCounteredPenalty);
	Integer(TEXT("AiMoveMergeBonus"), Rules.AiMoveMergeBonus);
	Integer(TEXT("AiProgressWeight"), Rules.AiProgressWeight);
	Integer(TEXT("AiTerrainBonus"), Rules.AiTerrainBonus);
	Integer(TEXT("AiCoverBonus"), Rules.AiCoverBonus);
	Integer(TEXT("AiTideAvoidPenalty"), Rules.AiTideAvoidPenalty);
	Integer(TEXT("AiTideAvoidTicks"), Rules.AiTideAvoidTicks);
	Integer(TEXT("AiDefendRange"), Rules.AiDefendRange);
	Integer(TEXT("AiDefendCount"), Rules.AiDefendCount);
	Integer(TEXT("AiRaidEvery"), Rules.AiRaidEvery);
	Integer(TEXT("AiRaidBaseBonus"), Rules.AiRaidBaseBonus);
	Number(TEXT("AiIntentRatio"), Rules.AiIntentRatio);
	Number(TEXT("StarHpRatio2"), Rules.StarHpRatio2);
	Number(TEXT("StarHpRatio3"), Rules.StarHpRatio3);
	Integer(TEXT("StarLostUnits2"), Rules.StarLostUnits2);
	Integer(TEXT("RewardBattle"), Rules.RewardBattle);
	Integer(TEXT("RewardElite"), Rules.RewardElite);
	Integer(TEXT("RewardBoss"), Rules.RewardBoss);
	Number(TEXT("StarMult1"), Rules.StarMult[0]);
	Number(TEXT("StarMult2"), Rules.StarMult[1]);
	Number(TEXT("StarMult3"), Rules.StarMult[2]);
	Integer(TEXT("FishReward"), Rules.FishReward);
	Integer(TEXT("FishRewardCap"), Rules.FishRewardCap);
	Number(TEXT("FirstClearRatio"), Rules.FirstClearRatio);
	Integer(TEXT("LoseShardLv1"), Rules.LoseShards[0]);
	Integer(TEXT("LoseShardLv2"), Rules.LoseShards[1]);
	Integer(TEXT("LoseShardLv3"), Rules.LoseShards[2]);
	if (!OutError.IsEmpty())
	{
		return false;
	}

	return ForEachRow<FCatLevelRow>(TEXT("Levels"), OutError, [this, &Tiers, &Bosses, &OutError](FName Name, const FCatLevelRow& Row)
	{
		FLevelConfig Level;
		Level.Id = Name;
		Level.Type = Row.Type == TEXT("boss") ? ELevelType::Boss : (Row.Type == TEXT("elite") ? ELevelType::Elite : ELevelType::Battle);
		Level.Cols = Row.Cols;
		Level.Rows = Row.Rows;
		Level.BaseRow = Row.BaseRow;
		const FBaseTier* EnemyTier = Tiers.Find(Row.EnemyBaseTier);
		const FBaseTier* PlayerTier = Tiers.Find(Row.PlayerBaseTier);
		if (!EnemyTier || !PlayerTier)
		{
			OutError = FString::Printf(TEXT("%s 的大本营档位认不出"), *Name.ToString());
			return false;
		}
		Level.EnemyBase = *EnemyTier;
		Level.PlayerBase = *PlayerTier;
		Level.bHasPlayerBase = Row.HasPlayerBase != 0;
		Level.PlayerPool = Row.PlayerPool;
		Level.EnemyPool = Row.EnemyPool;
		Level.PlayerBeltInterval = Row.PlayerBeltInterval;
		Level.EnemyBeltInterval = Row.EnemyBeltInterval;
		Level.PlayerBeltPreset = Row.PlayerBeltPreset;
		Level.EnemyBeltPreset = Row.EnemyBeltPreset;
		Level.bHasCard = Row.HasCard != 0;
		Level.PlayerRandom = Row.PlayerRandom;
		Level.EnemyRandom = Row.EnemyRandom;
		Level.bFirstKillDrop = Row.FirstKillDrop != 0;
		Level.bStartFull = Row.StartFull != 0;
		Level.AiTier = Row.AiTier;
		Level.Tip = Row.Tip.Replace(TEXT("\\n"), TEXT("\n"));
		Level.GuideCount = FMath::Max(1, Row.GuideCount);
		if (!Row.FixedCard.IsEmpty())
		{
			Level.FixedCard = CatData::ParseCard(Row.FixedCard);
			if (!Level.FixedCard.IsSet())
			{
				OutError = FString::Printf(TEXT("%s 的固定卡认不出"), *Name.ToString());
				return false;
			}
		}
		if (!ParseTerrainList(Row.Terrains, Level.Terrains) || !ParseUnitList(Row.PlayerUnits, Level.PlayerUnits) || !ParseUnitList(Row.EnemyUnits, Level.EnemyUnits))
		{
			OutError = FString::Printf(TEXT("%s 的地形或单位列表写错了"), *Name.ToString());
			return false;
		}
		if (!Row.Boss.IsEmpty())
		{
			const FBossStats* Boss = Bosses.Find(Row.Boss);
			if (!Boss)
			{
				OutError = FString::Printf(TEXT("%s 的 Boss 认不出"), *Name.ToString());
				return false;
			}
			Level.Boss = *Boss;
		}
		Level.Mechanic = Row.Mechanic == TEXT("tide") ? EMechanic::Tide : EMechanic::None;
		if (!ParseGuideAction(Row.GuideAction, Level.GuideAction))
		{
			OutError = FString::Printf(TEXT("%s 的引导操作认不出"), *Name.ToString());
			return false;
		}
		Levels.Add(Name, Level);
		LevelOrder.Add(Name);
		return true;
	});
}
