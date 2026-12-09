// 规则层自动测试。数值在这里手写，不读 DataTable：测的是公式和确定性，不是当前的数值表。

#include "Battle.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FRulesConfig MakeRules()
	{
		FRulesConfig Rules;
		Rules.Units[0] = { 20, 40, 2 };
		Rules.Units[1] = { 30, 80, 2 };
		Rules.Units[2] = { 50, 120, 3 };
		Rules.EliteUnits[0] = { 40, 90, 2 };
		Rules.EliteUnits[1] = { 60, 130, 3 };
		Rules.Elements[(int32)EElement::Fire] = { 20, 1.25, EElement::Wind };
		Rules.Elements[(int32)EElement::Wind] = { 40, 0.8, EElement::Water };
		Rules.Elements[(int32)EElement::Water] = { 30, 1.0, EElement::Fire };
		Rules.Elements[(int32)EElement::Hero] = { 70, 2.0, EElement::Count };
		FTerrainStats& Water = Rules.Terrains[(int32)ETerrain::Water];
		Water.BoostElement = EElement::Water;
		Water.BoostMult = 1.3;
		Water.WeakElement = EElement::Fire;
		Water.WeakMult = 0.7;
		FTerrainStats& Lava = Rules.Terrains[(int32)ETerrain::Lava];
		Lava.BoostElement = EElement::Fire;
		Lava.BoostMult = 1.3;
		Lava.WeakElement = EElement::Water;
		Lava.WeakMult = 0.7;
		Rules.Terrains[(int32)ETerrain::High].DamageTakenMult = 0.7;
		Rules.Terrains[(int32)ETerrain::Grass].DodgeChance = 0.4;
		Rules.Terrains[(int32)ETerrain::Rift].bPassable = false;
		Rules.StepSeconds = 0.14;
		Rules.AtbFull = 1000;
		Rules.BaseSpeed = 20;
		Rules.BeltCapacity = 3;
		Rules.EnemyDeployInterval = 5;
		Rules.EnemyCardInterval = 28;
		Rules.EnemyCardChance = 0.4;
		Rules.EnemyCardUses = 2;
		Rules.EnemyChapterElementChance = 0.7;
		Rules.CounterMult = 1.2;
		Rules.CounteredMult = 0.8;
		Rules.DropRate[0] = 0.5;
		Rules.DropRate[1] = 0.7;
		Rules.DropRate[2] = 0.9;
		Rules.CatCost = 2;
		Rules.EliteCatCost = 3;
		Rules.UpgradeCost = 1;
		Rules.UpgradeHp = 40;
		Rules.UpgradeAtk = 10;
		Rules.EliteEvolveChance = 0.15;
		Rules.TideInterval = 20;
		Rules.SwapMaxCol = 7;
		Rules.AiKillBonus = 100;
		Rules.AiCounterBonus = 30;
		Rules.AiTargetCounterBonus = 20;
		Rules.AiMoveCounteredPenalty = 6;
		Rules.AiMoveMergeBonus = 6;
		Rules.AiProgressWeight = 10;
		Rules.AiTerrainBonus = 8;
		Rules.AiCoverBonus = 4;
		Rules.AiTideAvoidPenalty = 12;
		Rules.AiTideAvoidTicks = 6;
		Rules.AiDefendRange = 3;
		Rules.AiDefendCount = 2;
		Rules.AiRaidEvery = 3;
		Rules.AiRaidBaseBonus = 50;
		Rules.AiIntentRatio = 0.7;
		Rules.StarHpRatio2 = 0.5;
		Rules.StarHpRatio3 = 0.8;
		Rules.StarLostUnits2 = 3;
		Rules.RewardBattle = 20;
		Rules.RewardElite = 35;
		Rules.RewardBoss = 60;
		Rules.StarMult[0] = 1;
		Rules.StarMult[1] = 1.5;
		Rules.StarMult[2] = 2;
		Rules.FishReward = 5;
		Rules.FishRewardCap = 50;
		Rules.FirstClearRatio = 0.5;
		return Rules;
	}

	FLevelConfig MakeLevel()
	{
		FLevelConfig Level;
		Level.Id = TEXT("test");
		Level.Cols = 10;
		Level.Rows = 8;
		Level.BaseRow = 4;
		Level.EnemyBase = { 130, 13, 1 };
		Level.PlayerBase = { 100, 10, 1 };
		Level.bHasPlayerBase = true;
		Level.PlayerPool = 5;
		Level.EnemyPool = 8;
		Level.PlayerBeltInterval = 30;
		Level.EnemyBeltInterval = 30;
		Level.PlayerBeltPreset = 1;
		Level.bHasCard = true;
		Level.Terrains.Add({ ETerrain::Water, { 3, 2 } });
		Level.Terrains.Add({ ETerrain::Grass, { 5, 5 } });
		Level.Terrains.Add({ ETerrain::High, { 4, 1 } });
		Level.Terrains.Add({ ETerrain::Rift, { 4, 3 } });
		Level.PlayerUnits = { { EElement::Fire, 1 }, { EElement::Wind, 1 }, { EElement::Water, 1 } };
		Level.EnemyRandom = 6;
		Level.Mechanic = EMechanic::Tide;
		Level.AiTier = 3;
		return Level;
	}

	FString RunScripted(const FRulesConfig& Rules, const FLevelConfig& Level, int32 Seed, const TArray<FBattleCommand>* Replay, TArray<FBattleCommand>* OutCommands)
	{
		FBattleSetup Setup;
		Setup.Seed = Seed;
		Setup.Hand = { ECard::Water };
		Setup.CardUses = 1;
		FBattle Battle(Rules, Level, Setup);
		if (Replay)
		{
			for (const FBattleCommand& Command : *Replay)
			{
				while (Battle.GetState().Tick < Command.Tick)
				{
					Battle.Step();
				}
				Battle.Apply(Command);
			}
		}
		else
		{
			FBattleCommand Auto;
			Auto.Type = EBattleCommand::SetAutoAttack;
			Auto.bFlag = true;
			Battle.Apply(Auto);
			for (int32 Tick = 0; Tick < 400; ++Tick)
			{
				Battle.Step();
				if (Tick == 40 && Battle.GetState().PlayerBelt.Num() > 0)
				{
					FBattleCommand Deploy;
					Deploy.Type = EBattleCommand::Deploy;
					Deploy.A = Battle.GetDeploySpots(ESide::Player)[0];
					Battle.Apply(Deploy);
				}
			}
		}
		if (OutCommands)
		{
			*OutCommands = Battle.GetCommands();
		}
		const int32 EndTick = Replay ? 400 : Battle.GetState().Tick;
		while (Battle.GetState().Tick < EndTick && Battle.GetState().Result == EBattleResult::Ongoing)
		{
			Battle.Step();
		}
		FString Text = Battle.Dump();
		for (const FBattleEvent& Event : Battle.GetEvents())
		{
			Text += Battle.DescribeEvent(Event) + TEXT("\n");
		}
		return Text;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatDamageTest, "CatRules.Damage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCatDamageTest::RunTest(const FString& Parameters)
{
	const FRulesConfig Rules = MakeRules();
	const auto Damage = [&Rules](int32 Atk, EElement Att, ETerrain AttT, EElement Def, ETerrain DefT, bool bExpect = false)
	{
		return FBattle::CalcDamage(Rules, Atk, Att, AttT, Def, DefT, bExpect);
	};
	const EElement F = EElement::Fire, A = EElement::Wind, W = EElement::Water, H = EElement::Hero;
	const ETerrain None = ETerrain::None;

	TestEqual(TEXT("克制 25*1.2"), Damage(25, F, None, A, None), 30);
	TestEqual(TEXT("被克 16*0.8=12.8"), Damage(16, A, None, F, None), 13);
	TestEqual(TEXT("同系无修正"), Damage(20, W, None, W, None), 20);
	TestEqual(TEXT("主角不参与克制"), Damage(40, H, None, W, None), 40);
	TestEqual(TEXT("被主角打也不克制"), Damage(20, W, None, H, None), 20);
	TestEqual(TEXT("水猫站水域打火 20*1.2*1.3=31.2"), Damage(20, W, ETerrain::Water, F, None), 31);
	TestEqual(TEXT("火猫站水域打水 25*0.8*0.7=14"), Damage(25, F, ETerrain::Water, W, None), 14);
	TestEqual(TEXT("火猫站火焰地打风 25*1.2*1.3=39"), Damage(25, F, ETerrain::Lava, A, None), 39);
	TestEqual(TEXT("水猫站火焰地同系 20*0.7"), Damage(20, W, ETerrain::Lava, W, None), 14);
	TestEqual(TEXT("目标在高地 25*1.2*0.7=21"), Damage(25, F, None, A, ETerrain::High), 21);
	TestEqual(TEXT(".5 向上取整 5*0.7=3.5"), Damage(5, W, None, W, ETerrain::High), 4);
	TestEqual(TEXT("L2 火猫打风 38*1.2=45.6"), Damage(38, F, None, A, None), 46);
	TestEqual(TEXT("最低 1"), Damage(1, A, None, F, ETerrain::High), 1);
	TestEqual(TEXT("草丛掷骰时不计闪避"), Damage(20, W, None, W, ETerrain::Grass), 20);
	TestEqual(TEXT("AI 估分按期望 20*0.6"), Damage(20, W, None, W, ETerrain::Grass, true), 12);

	// 单位面板：等级数值 × 攻击系数后取整，合成后重算并回满血。
	FLevelConfig Level = MakeLevel();
	Level.EnemyRandom = 0;
	Level.PlayerUnits = { { EElement::Fire, 2 }, { EElement::Wind, 1 }, { EElement::Hero, 1 } };
	FBattleSetup Setup;
	FBattle Battle(Rules, Level, Setup);
	TestEqual(TEXT("L2 火猫攻击 30*1.25=37.5"), Battle.GetState().Units[0].Atk, 38);
	TestEqual(TEXT("L1 风猫攻击 20*0.8"), Battle.GetState().Units[1].Atk, 16);
	TestEqual(TEXT("主角攻击 20*2"), Battle.GetState().Units[2].Atk, 40);
	TestEqual(TEXT("主角速度"), Battle.GetState().Units[2].Speed, 70);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCatDeterminismTest, "CatRules.Determinism", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCatDeterminismTest::RunTest(const FString& Parameters)
{
	const FRulesConfig Rules = MakeRules();
	const FLevelConfig Level = MakeLevel();

	TArray<FBattleCommand> Commands;
	const FString First = RunScripted(Rules, Level, 42, nullptr, &Commands);
	const FString Second = RunScripted(Rules, Level, 42, nullptr, nullptr);
	TestTrue(TEXT("同种子跑两遍，事件和终局逐字一致"), First == Second);

	const FString Replayed = RunScripted(Rules, Level, 42, &Commands, nullptr);
	TestTrue(TEXT("按记录的指令重放，结果一致"), First == Replayed);

	const FString Other = RunScripted(Rules, Level, 43, nullptr, nullptr);
	TestTrue(TEXT("换种子结果不同"), First != Other);

	// 撤回要回到操作前的整局状态，包括计时器和随机流。
	FBattleSetup Setup;
	Setup.Seed = 7;
	FBattle Battle(Rules, Level, Setup);
	for (int32 Tick = 0; Tick < 10; ++Tick)
	{
		Battle.Step();
	}
	const FString Before = Battle.Dump();
	const int32 RandomBefore = Battle.GetState().Streams[0].GetCurrentSeed();
	FBattleCommand Deploy;
	Deploy.Type = EBattleCommand::Deploy;
	Deploy.A = Battle.GetDeploySpots(ESide::Player)[0];
	TestTrue(TEXT("部署成功"), Battle.Apply(Deploy));
	for (int32 Tick = 0; Tick < 30; ++Tick)
	{
		Battle.Step();
	}
	FBattleCommand UndoCommand;
	UndoCommand.Type = EBattleCommand::Undo;
	TestTrue(TEXT("撤回成功"), Battle.Apply(UndoCommand));
	TestEqual(TEXT("撤回后棋盘和计时器回到操作前"), Battle.Dump(), Before);
	TestEqual(TEXT("撤回后随机流回到操作前"), Battle.GetState().Streams[0].GetCurrentSeed(), RandomBefore);
	return true;
}

#endif
