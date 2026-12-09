#include "Battle/BattleSubsystem.h"

#include "Misc/Crc.h"

void UBattleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UBattleSubsystem::Tick));
}

void UBattleSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Battle.Reset();
	Super::Deinitialize();
}

bool UBattleSubsystem::EnsureData()
{
	if (bDataLoaded)
	{
		return true;
	}
	FString Error;
	bDataLoaded = Data.Load(Error);
	if (!bDataLoaded)
	{
		UE_LOG(LogCat, Error, TEXT("数据表读取失败：%s"), *Error);
	}
	return bDataLoaded;
}

FBattleSetup UBattleSubsystem::MakeSetup(const FLevelConfig& Level, int32 Seed) const
{
	FBattleSetup Setup;
	Setup.Seed = Seed;
	if (Level.bHasCard)
	{
		// S4 接上成长树和三选一之前，手牌只有固定卡或默认解锁的裂谷卡。
		Setup.Hand.Add(Level.FixedCard.Get(ECard::Rift));
		Setup.CardUses = Data.Rules.BaseCardUses;
	}
	return Setup;
}

const FLevelConfig* UBattleSubsystem::FindLevel(FName LevelId)
{
	return EnsureData() ? Data.Levels.Find(LevelId) : nullptr;
}

bool UBattleSubsystem::StartBattle(FName LevelId, int32 Seed)
{
	const FLevelConfig* Level = FindLevel(LevelId);
	if (!Level)
	{
		UE_LOG(LogCat, Warning, TEXT("没有关卡 %s"), *LevelId.ToString());
		return false;
	}
	return StartBattle(LevelId, MakeSetup(*Level, Seed));
}

bool UBattleSubsystem::StartBattle(FName LevelId, const FBattleSetup& Setup)
{
	const FLevelConfig* Level = FindLevel(LevelId);
	if (!Level)
	{
		UE_LOG(LogCat, Warning, TEXT("没有关卡 %s"), *LevelId.ToString());
		return false;
	}
	Battle = MakeUnique<FBattle>(Data.Rules, *Level, Setup);
	NextEvent = 0;
	Accumulator = 0.f;
	bPaused = false;
	FlushEvents();
	LogDump();
	OnBattleStarted.Broadcast();
	return true;
}

void UBattleSubsystem::StepBattle(int32 Count)
{
	if (!Battle)
	{
		return;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Battle->Step();
	}
	FlushEvents();
}

bool UBattleSubsystem::ApplyCommand(const FBattleCommand& Command)
{
	if (!Battle)
	{
		UE_LOG(LogCat, Warning, TEXT("还没开局，先用 Cat.Start"));
		return false;
	}
	FString Error;
	const bool bOk = Battle->Apply(Command, &Error);
	if (!bOk)
	{
		UE_LOG(LogCat, Warning, TEXT("指令被拒绝：%s"), *Error);
		LastRejection = Error;
	}
	FlushEvents();
	return bOk;
}

void UBattleSubsystem::GiveAllCards(int32 Uses)
{
	if (!Battle)
	{
		return;
	}
	// GM 用：换一局带全部手牌的新战斗，种子和关卡不变，指令记录清空。
	FBattleSetup Setup = Battle->GetSetup();
	Setup.Hand.Reset();
	for (int32 Index = 0; Index < (int32)ECard::Count; ++Index)
	{
		Setup.Hand.Add((ECard)Index);
	}
	Setup.CardUses = Uses;
	const FLevelConfig Level = Battle->GetLevel();
	Battle = MakeUnique<FBattle>(Data.Rules, Level, Setup);
	NextEvent = 0;
	FlushEvents();
	OnBattleStarted.Broadcast();
}

void UBattleSubsystem::LogDump()
{
	if (!Battle)
	{
		UE_LOG(LogCat, Warning, TEXT("还没开局，先用 Cat.Start"));
		return;
	}
	TArray<FString> Lines;
	Battle->Dump().ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		UE_LOG(LogCat, Display, TEXT("%s"), *Line);
	}
}

void UBattleSubsystem::FlushEvents()
{
	if (!Battle)
	{
		return;
	}
	const TArray<FBattleEvent>& Events = Battle->GetEvents();
	for (; NextEvent < Events.Num(); ++NextEvent)
	{
		UE_LOG(LogCat, Display, TEXT("%s"), *Battle->DescribeEvent(Events[NextEvent]));
	}
}

bool UBattleSubsystem::Tick(float DeltaTime)
{
	if (!Battle || bPaused || Battle->GetState().Result != EBattleResult::Ongoing)
	{
		return true;
	}
	Accumulator += DeltaTime;
	const float StepSeconds = (float)Battle->GetRules().StepSeconds;
	bool bStepped = false;
	while (Accumulator >= StepSeconds)
	{
		Accumulator -= StepSeconds;
		Battle->Step();
		bStepped = true;
	}
	if (bStepped)
	{
		FlushEvents();
	}
	return true;
}

void UBattleSubsystem::Simulate(FName LevelId, int32 Seed, int32 MaxSteps, bool bQuiet, bool bBot)
{
	if (!EnsureData())
	{
		return;
	}
	const FLevelConfig* Level = Data.Levels.Find(LevelId);
	if (!Level)
	{
		UE_LOG(LogCat, Warning, TEXT("没有关卡 %s"), *LevelId.ToString());
		return;
	}
	FBattle Sim(Data.Rules, *Level, MakeSetup(*Level, Seed));
	FBattleCommand Release;
	Release.Type = EBattleCommand::ReleaseGuide;
	Sim.Apply(Release);
	if (!bBot)
	{
		FBattleCommand Auto;
		Auto.Type = EBattleCommand::SetAutoAttack;
		Auto.bFlag = true;
		Sim.Apply(Auto);
	}
	for (int32 Index = 0; Index < MaxSteps && Sim.GetState().Result == EBattleResult::Ongoing; ++Index)
	{
		Sim.Step();
		if (bBot && Sim.GetState().Result == EBattleResult::Ongoing)
		{
			Sim.RunBot();
		}
	}

	uint32 Crc = 0;
	int32 EnemyMoves = 0;
	int32 BackMoves = 0;
	int32 FirstContact = -1;
	int32 EnemyCards = 0;
	TMap<int32, TPair<FCell, FCell>> LastMoves;
	for (const FBattleEvent& Event : Sim.GetEvents())
	{
		if (Event.Type == EBattleEvent::Moved && Event.Side == ESide::Enemy)
		{
			++EnemyMoves;
			const TPair<FCell, FCell>* Last = LastMoves.Find(Event.UnitId);
			if (Last && Last->Key == Event.B && Last->Value == Event.A)
			{
				++BackMoves;
			}
			LastMoves.Add(Event.UnitId, TPair<FCell, FCell>(Event.A, Event.B));
		}
		if (FirstContact < 0 && (Event.Type == EBattleEvent::UnitHit || Event.Type == EBattleEvent::Dodged))
		{
			FirstContact = Event.Tick;
		}
		if (Event.Type == EBattleEvent::TerrainChanged && Event.Side == ESide::Enemy)
		{
			++EnemyCards;
		}
		const FString Text = Sim.DescribeEvent(Event);
		Crc = FCrc::StrCrc32(*Text, Crc);
		if (!bQuiet)
		{
			UE_LOG(LogCat, Display, TEXT("%s"), *Text);
		}
	}
	TArray<FString> Lines;
	Sim.Dump().ParseIntoArrayLines(Lines);
	for (const FString& Line : Lines)
	{
		UE_LOG(LogCat, Display, TEXT("%s"), *Line);
	}
	const FBattleReward Reward = Sim.ComputeReward(true);
	UE_LOG(LogCat, Display, TEXT("SIM %s seed=%d steps=%d events=%d crc=%08x result=%d stars=%d reward=%d moves=%d back=%d contact=%d cards=%d lost=%d"),
		*LevelId.ToString(), Seed, Sim.GetState().Tick, Sim.GetEvents().Num(), Crc, (int32)Sim.GetState().Result, Sim.GetState().Stars, Reward.Total, EnemyMoves, BackMoves, FirstContact, EnemyCards, Sim.GetState().PlayerLost);
}
