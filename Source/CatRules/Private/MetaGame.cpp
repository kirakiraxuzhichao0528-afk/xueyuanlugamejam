#include "MetaGame.h"

#include "BattleInternal.h"

namespace
{
	const TCHAR* ElementKey(EElement Element)
	{
		switch (Element)
		{
		case EElement::Fire: return TEXT("fire");
		case EElement::Wind: return TEXT("wind");
		case EElement::Water: return TEXT("water");
		default: return TEXT("hero");
		}
	}

	// 和 demo 一样用正态分布，再夹到范围里
	int32 RollNormal(FRandomStream& Random, double Mean, double Dev, int32 Min, int32 Max)
	{
		double U = 0.0;
		double V = 0.0;
		while (U <= 0.0)
		{
			U = Random.FRand();
		}
		while (V <= 0.0)
		{
			V = Random.FRand();
		}
		const double Value = Mean + Dev * FMath::Sqrt(-2.0 * FMath::Loge(U)) * FMath::Cos(2.0 * PI * V);
		return FMath::Clamp(CatRules::JsRound(Value), Min, Max);
	}
}

const FMapNode* FMetaGame::FindNode(FName Id) const
{
	return Config.Nodes.FindByPredicate([Id](const FMapNode& Node) { return Node.Id == Id; });
}

const FMapNode* FMetaGame::FindNodeForLevel(FName Level) const
{
	return Config.Nodes.FindByPredicate([Level](const FMapNode& Node) { return Node.Level == Level; });
}

const FTreeItem* FMetaGame::FindTreeItem(FName Id) const
{
	return Config.Tree.FindByPredicate([Id](const FTreeItem& Item) { return Item.Id == Id; });
}

bool FMetaGame::IsSkipped(FName NodeId) const
{
	const FMapNode* Node = FindNode(NodeId);
	if (!Node || Node->Branch == 0 || IsDone(NodeId))
	{
		return false;
	}
	for (const FMapNode& Other : Config.Nodes)
	{
		if (Other.Branch == Node->Branch && Other.Id != NodeId && IsDone(Other.Id))
		{
			return true;
		}
	}
	return false;
}

bool FMetaGame::IsUnlocked(FName NodeId) const
{
	const FMapNode* Node = FindNode(NodeId);
	if (!Node)
	{
		return false;
	}
	if (Node->Pre.Num() == 0)
	{
		return true;
	}
	for (const FName& Pre : Node->Pre)
	{
		if (IsDone(Pre))
		{
			return true;
		}
	}
	return false;
}

bool FMetaGame::IsPlayable(FName NodeId) const
{
	const FMapNode* Node = FindNode(NodeId);
	return Node && Node->Type != TEXT("start") && Node->Type != TEXT("end") && IsUnlocked(NodeId) && !IsDone(NodeId) && !IsSkipped(NodeId);
}

FName FMetaGame::NextLinearLevel() const
{
	for (const FName& Level : Config.LinearLevels)
	{
		const FMapNode* Node = FindNodeForLevel(Level);
		if (Node && !IsDone(Node->Id))
		{
			return Level;
		}
	}
	return NAME_None;
}

bool FMetaGame::CanBuyTree(const FTreeItem& Item) const
{
	if (IsTreeOwned(Item) || Save.Coins < Item.Price)
	{
		return false;
	}
	for (const FName& Parent : Item.Parents)
	{
		if (!Save.TreeOwned.Contains(Parent))
		{
			return false;
		}
	}
	return true;
}

bool FMetaGame::BuyTree(FName Id)
{
	const FTreeItem* Item = FindTreeItem(Id);
	if (!Item || !CanBuyTree(*Item))
	{
		return false;
	}
	Save.Coins -= Item->Price;
	Save.TreeOwned.Add(Id);
	return true;
}

TArray<ECard> FMetaGame::UnlockedCards() const
{
	TArray<ECard> Cards;
	Cards.Add(ECard::Rift); // 裂谷卡开局就有，不进成长树
	for (const FTreeItem& Item : Config.Tree)
	{
		if (Item.Card.IsSet() && IsTreeOwned(Item))
		{
			Cards.AddUnique(Item.Card.GetValue());
		}
	}
	return Cards;
}

TArray<ECard> FMetaGame::DrawDeck(FRandomStream& Random) const
{
	TArray<ECard> Pool = UnlockedCards();
	for (int32 Index = Pool.Num() - 1; Index > 0; --Index)
	{
		Pool.Swap(Index, Random.RandHelper(Index + 1));
	}
	if (Pool.Num() > Config.DeckChoices)
	{
		Pool.SetNum(Config.DeckChoices);
	}
	return Pool;
}

void FMetaGame::FillSetup(FBattleSetup& Setup, const FLevelConfig& Level, TOptional<ECard> Chosen) const
{
	Setup.BuffAtk = 0;
	Setup.BuffHp = 0;
	Setup.BuffSpeed = 0;
	Setup.CardUses = 0;
	Setup.Hand.Reset();
	Setup.UnlockedElites.Reset();
	int32 ExtraUses = 0;
	for (const FTreeItem& Item : Config.Tree)
	{
		if (!IsTreeOwned(Item))
		{
			continue;
		}
		if (Item.Kind == TEXT("buff"))
		{
			if (Item.Buff == TEXT("atk"))
			{
				Setup.BuffAtk += Item.Value;
			}
			else if (Item.Buff == TEXT("hp"))
			{
				Setup.BuffHp += Item.Value;
			}
			else if (Item.Buff == TEXT("speed"))
			{
				Setup.BuffSpeed += Item.Value;
			}
		}
		else if (Item.Kind == TEXT("carduse"))
		{
			++ExtraUses;
		}
		else if (Item.Elite.IsSet())
		{
			Setup.UnlockedElites.Add(Item.Elite.GetValue());
		}
	}
	if (Level.bHasCard)
	{
		const TOptional<ECard> Card = Level.FixedCard.IsSet() ? Level.FixedCard : Chosen;
		if (Card.IsSet())
		{
			Setup.Hand.Add(Card.GetValue());
		}
		Setup.CardUses = Config.BaseCardUses + ExtraUses;
	}
}

void FMetaGame::MarkDone(FName NodeId)
{
	Save.Done.AddUnique(NodeId);
	if (Config.TreeUnlockNodes.Contains(NodeId))
	{
		Save.bTreeUnlocked = true;
	}
}

FName FMetaGame::CodexId(ESide Side, EElement Element, int32 UnitLevel)
{
	return FName(*FString::Printf(TEXT("%s_%s_%d"), Side == ESide::Player ? TEXT("p") : TEXT("e"), ElementKey(Element), UnitLevel));
}

FName FMetaGame::BossCodexId(EElement Element)
{
	return FName(*FString::Printf(TEXT("boss_%s"), ElementKey(Element)));
}

void FMetaGame::RecordCodex(const TArray<FBattleEvent>& Events, const FBattleState& State, const FLevelConfig& Level)
{
	const EElement Starters[] = { EElement::Fire, EElement::Wind, EElement::Water };
	for (EElement Element : Starters)
	{
		Save.Codex.AddUnique(CodexId(ESide::Player, Element, 1));
	}
	for (const FBattleEvent& Event : Events)
	{
		if (Event.Type == EBattleEvent::Merged)
		{
			Save.Codex.AddUnique(CodexId(Event.Side, Event.Element, Event.Level));
		}
		else if (Event.Type == EBattleEvent::UnitDied && Event.Side == ESide::Enemy)
		{
			Save.Codex.AddUnique(CodexId(ESide::Enemy, Event.Element, Event.Level));
		}
	}
	if (Level.Boss.IsSet() && State.Result == EBattleResult::Win)
	{
		Save.Codex.AddUnique(BossCodexId(Level.Boss.GetValue().Element));
	}
}

int32 FMetaGame::RollSpecial(FName Type, FRandomStream& Random) const
{
	return Type == TEXT("chest")
		? RollNormal(Random, Config.ChestMean, Config.ChestDev, Config.ChestMin, Config.ChestMax)
		: RollNormal(Random, Config.EventMean, Config.EventDev, Config.EventMin, Config.EventMax);
}
