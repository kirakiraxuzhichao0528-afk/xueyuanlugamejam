// 文字棋盘与事件描述，给控制台和日志用。

#include "Battle.h"

namespace
{
	const TCHAR* ElementName(EElement Element)
	{
		switch (Element)
		{
		case EElement::Fire: return TEXT("火");
		case EElement::Wind: return TEXT("风");
		case EElement::Water: return TEXT("水");
		case EElement::Hero: return TEXT("主角");
		default: return TEXT("?");
		}
	}

	const TCHAR* TerrainName(ETerrain Terrain)
	{
		switch (Terrain)
		{
		case ETerrain::Water: return TEXT("水域");
		case ETerrain::Lava: return TEXT("火焰地");
		case ETerrain::High: return TEXT("高地");
		case ETerrain::Grass: return TEXT("草丛");
		case ETerrain::Rift: return TEXT("裂谷");
		default: return TEXT("无");
		}
	}

	TCHAR ElementLetter(const FUnit& Unit)
	{
		TCHAR Letter = TEXT('?');
		switch (Unit.Element)
		{
		case EElement::Fire: Letter = TEXT('F'); break;
		case EElement::Wind: Letter = TEXT('A'); break;
		case EElement::Water: Letter = TEXT('W'); break;
		case EElement::Hero: Letter = TEXT('H'); break;
		default: break;
		}
		if (Unit.bBoss)
		{
			Letter = TEXT('D');
		}
		return Unit.Side == ESide::Enemy ? FChar::ToLower(Letter) : Letter;
	}

	TCHAR TerrainLetter(ETerrain Terrain)
	{
		switch (Terrain)
		{
		case ETerrain::Water: return TEXT('~');
		case ETerrain::Lava: return TEXT('^');
		case ETerrain::High: return TEXT('#');
		case ETerrain::Grass: return TEXT('"');
		case ETerrain::Rift: return TEXT('X');
		default: return TEXT('.');
		}
	}

	FString UnitLabel(const FUnit& Unit)
	{
		return FString::Printf(TEXT("%s%s%sLv%d#%d"),
			Unit.Side == ESide::Player ? TEXT("我方") : TEXT("敌方"),
			Unit.bBoss ? TEXT("Boss ") : (Unit.bElite ? TEXT("精英") : TEXT("")),
			ElementName(Unit.Element), Unit.Level, Unit.Id);
	}

	const TCHAR* SideName(ESide Side)
	{
		return Side == ESide::Player ? TEXT("我方") : TEXT("敌方");
	}
}

FString FBattle::DescribeEvent(const FBattleEvent& Event) const
{
	const FString Prefix = FString::Printf(TEXT("[%d] "), Event.Tick);
	const FString Who = FString::Printf(TEXT("%s#%d"), SideName(Event.Side), Event.UnitId);
	const FString Target = FString::Printf(TEXT("#%d"), Event.TargetId);
	switch (Event.Type)
	{
	case EBattleEvent::Started:
		return Prefix + FString::Printf(TEXT("开局 %s %dx%d 种子 %d"), *Level.Id.ToString(), Level.Cols, Level.Rows, Setup.Seed);
	case EBattleEvent::BeltAdded:
		return Prefix + FString::Printf(TEXT("%s 上传送带：%s Lv%d"), *Who, ElementName(Event.Element), Event.Level);
	case EBattleEvent::Deployed:
		return Prefix + FString::Printf(TEXT("%s 部署到 (%d,%d)：%s Lv%d"), *Who, Event.A.Col, Event.A.Row, ElementName(Event.Element), Event.Level);
	case EBattleEvent::Moved:
		return Prefix + FString::Printf(TEXT("%s 从 (%d,%d) 走到 (%d,%d)"), *Who, Event.A.Col, Event.A.Row, Event.B.Col, Event.B.Row);
	case EBattleEvent::Merged:
		return Prefix + FString::Printf(TEXT("%s 合进 %s，变成 %s Lv%d"), *Who, *Target, ElementName(Event.Element), Event.Level);
	case EBattleEvent::UnitHit:
		return Prefix + FString::Printf(TEXT("%s 攻击 %s，%d 伤害"), *Who, *Target, Event.Value);
	case EBattleEvent::Dodged:
		return Prefix + FString::Printf(TEXT("%s 攻击 %s，被草丛闪避"), *Who, *Target);
	case EBattleEvent::UnitDied:
		return Prefix + FString::Printf(TEXT("%s 阵亡（%s Lv%d）"), *Who, ElementName(Event.Element), Event.Level);
	case EBattleEvent::BaseHit:
		return Prefix + FString::Printf(TEXT("%s 攻击大本营，%d 伤害"), *Who, Event.Value);
	case EBattleEvent::BaseFired:
		return Prefix + FString::Printf(TEXT("%s大本营开炮打 %s，%d 伤害"), SideName(Event.Side), *Target, Event.Value);
	case EBattleEvent::FishDropped:
		return Prefix + FString::Printf(TEXT("掉魔法石，现有 %d"), Event.Value);
	case EBattleEvent::FishSpent:
		return Prefix + FString::Printf(TEXT("花 %d 魔法石"), Event.Value);
	case EBattleEvent::BaseUpgraded:
		return Prefix + FString::Printf(TEXT("我方大本营升到 Lv%d"), Event.Value);
	case EBattleEvent::TerrainChanged:
		return Prefix + FString::Printf(TEXT("%s用卡：(%d,%d) 变成%s"), SideName(Event.Side), Event.A.Col, Event.A.Row, TerrainName(Event.Terrain));
	case EBattleEvent::CellsSwapped:
		return Prefix + FString::Printf(TEXT("交换 (%d,%d) 和 (%d,%d)"), Event.A.Col, Event.A.Row, Event.B.Col, Event.B.Row);
	case EBattleEvent::TideChanged:
		return Prefix + (Event.Value ? TEXT("涨潮") : TEXT("退潮"));
	case EBattleEvent::GuideReleased:
		return Prefix + TEXT("引导完成，敌人开始行动");
	case EBattleEvent::Undone:
		return Prefix + TEXT("撤回");
	case EBattleEvent::Ended:
		return Prefix + FString::Printf(TEXT("结束：%s，%d 星"), Event.Side == ESide::Player ? TEXT("胜利") : TEXT("失败"), Event.Value);
	}
	return Prefix;
}

FString FBattle::Dump() const
{
	FString Text = FString::Printf(TEXT("%s 第 %d 步 | 魔法石 %d | 用卡 %d | %s%s\n"),
		*Level.Id.ToString(), State.Tick, State.Fish, State.CardUses,
		State.Result == EBattleResult::Ongoing ? TEXT("进行中") : (State.Result == EBattleResult::Win ? TEXT("胜利") : TEXT("失败")),
		State.bEnemyPaused ? TEXT(" | 等引导") : TEXT(""));
	if (Level.bHasPlayerBase)
	{
		Text += FString::Printf(TEXT("我方大本营 Lv%d 血 %d/%d 攻 %d 条 %d\n"), State.PlayerBaseLevel, State.PlayerBaseHp, State.PlayerBaseMaxHp, State.PlayerBaseAtk, State.PlayerBaseAtb);
	}
	Text += FString::Printf(TEXT("敌方大本营 血 %d/%d 攻 %d 条 %d\n"), State.EnemyBaseHp, State.EnemyBaseMaxHp, State.EnemyBaseAtk, State.EnemyBaseAtb);
	Text += TEXT("       ");
	for (int32 Col = 0; Col < State.Cols; ++Col)
	{
		Text += FString::Printf(TEXT("%-3d"), Col);
	}
	Text += TEXT("\n");
	for (int32 Row = 0; Row < State.Rows; ++Row)
	{
		Text += FString::Printf(TEXT("%-3d "), Row);
		for (int32 Col = -1; Col <= State.Cols; ++Col)
		{
			const FCell Cell{ Col, Row };
			if (IsBaseCell(Cell, ESide::Player))
			{
				Text += TEXT("[P]");
			}
			else if (IsBaseCell(Cell, ESide::Enemy))
			{
				Text += TEXT("[E]");
			}
			else if (const FUnit* Unit = UnitAt(Cell))
			{
				Text += FString::Printf(TEXT("%c%d "), ElementLetter(*Unit), Unit->Level);
			}
			else if (Col < 0 || Col >= State.Cols)
			{
				Text += TEXT("   ");
			}
			else
			{
				Text += FString::Printf(TEXT("%c  "), InTide(Cell) ? TEXT('%') : TerrainLetter(TerrainAt(Cell)));
			}
		}
		Text += TEXT("\n");
	}
	Text += TEXT("图例：F火 A风 W水 H主角 D龙（小写是敌方，数字是等级）| ~水域 ^火焰地 #高地 \"草丛 X裂谷 %潮水\n");
	for (const FUnit& Unit : State.Units)
	{
		Text += FString::Printf(TEXT("%s (%d,%d) 血 %d/%d 攻 %d 速 %d 条 %d\n"), *UnitLabel(Unit), Unit.Col, Unit.Row, Unit.Hp, Unit.MaxHp, Unit.Atk, Unit.Speed, Unit.Atb);
	}
	const auto DumpBelt = [&Text](const TCHAR* Name, const TArray<FUnit>& Belt, int32 Pool)
	{
		Text += FString::Printf(TEXT("%s传送带（池 %d）："), Name, Pool);
		for (const FUnit& Unit : Belt)
		{
			Text += FString::Printf(TEXT(" %s%sLv%d"), Unit.bElite ? TEXT("精英") : TEXT(""), ElementName(Unit.Element), Unit.Level);
		}
		Text += TEXT("\n");
	};
	DumpBelt(TEXT("我方"), State.PlayerBelt, State.PlayerPool);
	DumpBelt(TEXT("敌方"), State.EnemyBelt, State.EnemyPool);
	return Text;
}
