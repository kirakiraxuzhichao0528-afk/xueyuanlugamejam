#include "Meta/MetaSubsystem.h"

#include "Components/AudioComponent.h"
#include "FileMediaSource.h"
#include "MediaPlayer.h"
#include "MediaSoundComponent.h"
#include "MediaTexture.h"
#include "Misc/Paths.h"
#include "Sound/SoundBase.h"

#include "Battle.h"
#include "Battle/BattleData.h"
#include "Battle/BattleRows.h"
#include "Battle/BattleSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SaveSlot = TEXT("CatSave");
	const FName IntroStory(TEXT("intro"));

	TArray<FName> SplitNames(const FString& Text)
	{
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, TEXT(";"));
		TArray<FName> Names;
		for (const FString& Part : Parts)
		{
			Names.Add(FName(*Part));
		}
		return Names;
	}

	FString NodeStoryKey(FName NodeId)
	{
		return NodeId.ToString();
	}
}

void UMetaSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Collection.InitializeDependency<UBattleSubsystem>();
	Super::Initialize(Collection);
}

UBattleSubsystem* UMetaSubsystem::GetBattles() const
{
	return GetGameInstance()->GetSubsystem<UBattleSubsystem>();
}

bool UMetaSubsystem::LoadConfig(FString& OutError)
{
	FMetaConfig& Config = Game.Config;
	const auto Table = [&OutError](const TCHAR* Name) -> const UDataTable*
	{
		const FString Path = FString::Printf(TEXT("/Game/Data/DT_%s.DT_%s"), Name, Name);
		const UDataTable* Found = LoadObject<UDataTable>(nullptr, *Path);
		if (!Found)
		{
			OutError += FString::Printf(TEXT("读不到 %s；"), *Path);
		}
		return Found;
	};
	const UDataTable* TreeTable = Table(TEXT("Tree"));
	const UDataTable* NodeTable = Table(TEXT("MapNodes"));
	const UDataTable* CellTable = Table(TEXT("MapCells"));
	const UDataTable* EdgeTable = Table(TEXT("MapEdges"));
	const UDataTable* StoryTable = Table(TEXT("Story"));
	const UDataTable* ConstantTable = Table(TEXT("Constants"));
	if (!OutError.IsEmpty())
	{
		return false;
	}

	Config = FMetaConfig();
	TreeTable->ForeachRow<FCatTreeRow>(TEXT("Meta"), [&Config](const FName& Name, const FCatTreeRow& Row)
	{
		FTreeItem Item;
		Item.Id = Name;
		Item.Kind = FName(*Row.Kind);
		Item.Buff = FName(*Row.Buff);
		Item.Value = Row.Val;
		Item.Label = Row.Label;
		Item.Price = Row.Price;
		Item.Parents = SplitNames(Row.Parents);
		if (!Row.Card.IsEmpty())
		{
			Item.Card = CatData::ParseCard(Row.Card);
		}
		if (!Row.Elite.IsEmpty())
		{
			Item.Elite = CatData::ParseElement(Row.Elite);
		}
		Item.Pos = FVector2D(Row.X, Row.Y);
		Config.Tree.Add(Item);
	});
	NodeTable->ForeachRow<FCatMapNodeRow>(TEXT("Meta"), [&Config](const FName& Name, const FCatMapNodeRow& Row)
	{
		FMapNode Node;
		Node.Id = Name;
		Node.Type = FName(*Row.Type);
		Node.Col = Row.Col;
		Node.Row = Row.Row;
		Node.Num = Row.Num;
		Node.Level = Row.Level.IsEmpty() ? NAME_None : FName(*Row.Level);
		Node.Pre = SplitNames(Row.Pre);
		Node.Branch = Row.Branch;
		Config.Nodes.Add(Node);
	});
	CellTable->ForeachRow<FCatMapCellRow>(TEXT("Meta"), [&Config](const FName&, const FCatMapCellRow& Row)
	{
		Config.Cells.Add(FMapCell{ Row.Col, Row.Row, FName(*Row.Terrain) });
	});
	EdgeTable->ForeachRow<FCatMapEdgeRow>(TEXT("Meta"), [&Config](const FName&, const FCatMapEdgeRow& Row)
	{
		Config.Edges.Add(FMapEdge{ FCell{ Row.FromCol, Row.FromRow }, FCell{ Row.ToCol, Row.ToRow } });
	});
	StoryTable->ForeachRow<FCatStoryRow>(TEXT("Meta"), [&Config](const FName& Name, const FCatStoryRow& Row)
	{
		Config.StoryOrder.Add(Name);
		FStoryEntry Entry;
		Entry.Title = Row.Title;
		Entry.Text = Row.Text.Replace(TEXT("\\n"), TEXT("\n"));
		Row.Images.ParseIntoArray(Entry.Images, TEXT(";"), true);
		Config.Stories.Add(Name, Entry);
	});

	const auto Number = [ConstantTable, &OutError](const TCHAR* Name) -> double
	{
		const FCatConstantRow* Row = ConstantTable->FindRow<FCatConstantRow>(Name, TEXT("Meta"), false);
		if (!Row)
		{
			OutError += FString::Printf(TEXT("Constants 缺 %s；"), Name);
			return 0.0;
		}
		return Row->Value;
	};
	Config.BaseCardUses = FMath::RoundToInt32(Number(TEXT("BaseCardUses")));
	Config.ChestMean = Number(TEXT("ChestMean"));
	Config.ChestDev = Number(TEXT("ChestDev"));
	Config.ChestMin = FMath::RoundToInt32(Number(TEXT("ChestMin")));
	Config.ChestMax = FMath::RoundToInt32(Number(TEXT("ChestMax")));
	Config.EventMean = Number(TEXT("EventMean"));
	Config.EventDev = Number(TEXT("EventDev"));
	Config.EventMin = FMath::RoundToInt32(Number(TEXT("EventMin")));
	Config.EventMax = FMath::RoundToInt32(Number(TEXT("EventMax")));
	Config.DeckChoices = FMath::RoundToInt32(Number(TEXT("DeckChoices")));
	// 流程上的固定节点，配置表写死的：前三关连打，b3 后开地图，b4 岔路后开成长树
	Config.LinearLevels = { TEXT("b1"), TEXT("b2"), TEXT("b3") };
	Config.MapUnlockNode = TEXT("c1_b3");
	Config.TreeUnlockNodes = { TEXT("c1_ch1"), TEXT("c1_ev1") };
	return OutError.IsEmpty();
}

void UMetaSubsystem::LoadSave()
{
	Game.Save = FMetaSave();
	if (const UCatSaveGame* Loaded = Cast<UCatSaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlot, 0)))
	{
		Game.Save.Coins = Loaded->Coins;
		Game.Save.bIntroDone = Loaded->bIntroDone;
		Game.Save.bTreeUnlocked = Loaded->bTreeUnlocked;
		Game.Save.bTreeUnlockShown = Loaded->bTreeUnlockShown;
		Game.Save.Done = Loaded->Done;
		Game.Save.TreeOwned = Loaded->TreeOwned;
		Game.Save.Codex = Loaded->Codex;
		Game.Save.SeenStories = Loaded->SeenStories;
		Game.Save.RandomSeed = Loaded->RandomSeed;
		Game.Save.Volume = Loaded->Volume;
	}
	// 旧存档没记看过哪些剧情：走过的节点、看过的序章和解锁技能树都算看过
	TArray<FName>& Seen = Game.Save.SeenStories;
	for (const FName& Node : Game.Save.Done)
	{
		Seen.AddUnique(FName(*NodeStoryKey(Node)));
	}
	if (Game.Save.bIntroDone)
	{
		Seen.AddUnique(IntroStory);
	}
	if (Game.Save.bTreeUnlockShown)
	{
		Seen.AddUnique(TEXT("tree_unlock"));
	}
	Random.Initialize(Game.Save.RandomSeed);
}

void UMetaSubsystem::WriteSave()
{
	Game.Save.RandomSeed = Random.GetCurrentSeed();
	UCatSaveGame* Saved = Cast<UCatSaveGame>(UGameplayStatics::CreateSaveGameObject(UCatSaveGame::StaticClass()));
	Saved->Coins = Game.Save.Coins;
	Saved->bIntroDone = Game.Save.bIntroDone;
	Saved->bTreeUnlocked = Game.Save.bTreeUnlocked;
	Saved->bTreeUnlockShown = Game.Save.bTreeUnlockShown;
	Saved->Done = Game.Save.Done;
	Saved->TreeOwned = Game.Save.TreeOwned;
	Saved->Codex = Game.Save.Codex;
	Saved->SeenStories = Game.Save.SeenStories;
	Saved->RandomSeed = Game.Save.RandomSeed;
	Saved->Volume = Game.Save.Volume;
	UGameplayStatics::SaveGameToSlot(Saved, SaveSlot, 0);
}

void UMetaSubsystem::Begin(FName ForceLevel, int32 ForceSeed)
{
	if (!bConfigLoaded)
	{
		FString Error;
		bConfigLoaded = LoadConfig(Error) && GetBattles()->EnsureData();
		if (!bConfigLoaded)
		{
			UE_LOG(LogCat, Error, TEXT("局外数据读取失败：%s"), *Error);
			return;
		}
	}
	LoadSave();

	if (!ForceLevel.IsNone())
	{
		StartLevel(ForceLevel, TOptional<ECard>(ECard::Rift), ForceSeed);
		return;
	}
	ShowScreen(ECatScreen::Title);
}

void UMetaSubsystem::StartFromTitle()
{
	if (!bConfigLoaded)
	{
		return;
	}
	// 序章改由开局动画讲（2026-11-11 策划要求：标题页点开始后播，播完直接进教学关）；主页的书里还能看序章文字。
	PlayOpening(nullptr);
}

void UMetaSubsystem::ReplayOpening()
{
	PlayOpening([this]() { ShowScreen(ECatScreen::Book); });
}

void UMetaSubsystem::PlayOpening(TFunction<void()> OnDone)
{
	MovieDone = MoveTemp(OnDone);
	// 视频在 Content/Movies/Opening.mp4，打包时作为普通文件带上（DirectoriesToAlwaysStageAsNonUFS=Movies）
	const FString Path = FPaths::ProjectContentDir() / TEXT("Movies/Opening.mp4");
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World || !FPaths::FileExists(Path))
	{
		FinishMovie();
		return;
	}
	if (!MoviePlayer)
	{
		MoviePlayer = NewObject<UMediaPlayer>(this);
		MoviePlayer->PlayOnOpen = true;
		MoviePlayer->OnEndReached.AddDynamic(this, &UMetaSubsystem::FinishMovie);
		MovieTexture = NewObject<UMediaTexture>(this);
		MovieTexture->AutoClear = true;
		MovieTexture->SetMediaPlayer(MoviePlayer);
		MovieTexture->UpdateResource();
		MovieSource = NewObject<UFileMediaSource>(this);
		MovieSource->SetFilePath(Path);
	}
	if (!MovieSound)
	{
		MovieSound = NewObject<UMediaSoundComponent>(World->GetWorldSettings());
		MovieSound->SetMediaPlayer(MoviePlayer);
		MovieSound->bIsUISound = true;
		MovieSound->RegisterComponentWithWorld(World);
	}
	MovieSound->Start();
	ShowScreen(ECatScreen::Movie);
	if (!MoviePlayer->OpenSource(MovieSource))
	{
		FinishMovie();
	}
}

void UMetaSubsystem::FinishMovie()
{
	if (MoviePlayer)
	{
		MoviePlayer->Close();
	}
	if (MovieSound)
	{
		MovieSound->Stop();
	}
	if (!Game.Save.bIntroDone)
	{
		Game.Save.bIntroDone = true;
		Game.Save.SeenStories.AddUnique(IntroStory);
		WriteSave();
	}
	// 从标题页开始时接着打教学关；从剧情书重看时回剧情书
	TFunction<void()> Done = MoveTemp(MovieDone);
	MovieDone = nullptr;
	if (Done)
	{
		Done();
	}
	else
	{
		GoToNextAfterProgress();
	}
}

void UMetaSubsystem::GoToNextAfterProgress()
{
	const FName Next = Game.NextLinearLevel();
	if (Next.IsNone())
	{
		ShowScreen(ECatScreen::Home);
		return;
	}
	if (const FMapNode* Node = Game.FindNodeForLevel(Next))
	{
		const FMapNode NodeCopy = *Node;
		ShowStory(Node->Id, [this, NodeCopy]() { StartNode(NodeCopy); });
	}
}

void UMetaSubsystem::PlayMusic(const TCHAR* Track)
{
	if (MusicTrack == Track && Music && Music->IsPlaying())
	{
		return;
	}
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const FString Path = FString::Printf(TEXT("/Game/Art/Audio/S_%s.S_%s"), Track, Track);
	USoundBase* Sound = LoadObject<USoundBase>(nullptr, *Path);
	if (!World || !Sound)
	{
		return;
	}
	if (Music)
	{
		Music->Stop();
	}
	Music = UGameplayStatics::CreateSound2D(World, Sound, Game.Save.Volume, 1.f, 0.f, nullptr, true, false);
	if (Music)
	{
		Music->Play();
	}
	MusicTrack = Track;
}

void UMetaSubsystem::ShowScreen(ECatScreen NewScreen)
{
	Screen = NewScreen;
	// 战斗放局内音乐，除此之外所有界面（含剧情）放局外音乐（2026-11-11 定）；开局动画自带声音，播时停掉
	if (NewScreen == ECatScreen::Movie)
	{
		if (Music)
		{
			Music->Stop();
		}
		MusicTrack.Reset();
	}
	else if (NewScreen == ECatScreen::Battle)
	{
		PlayMusic(TEXT("BgmBattle"));
	}
	else if (NewScreen != ECatScreen::None)
	{
		PlayMusic(TEXT("BgmMeta"));
	}
	if (NewScreen != ECatScreen::Battle && GetBattles())
	{
		GetBattles()->SetPaused(true);
	}
	OnScreenChanged.Broadcast();
}

void UMetaSubsystem::ShowStory(FName StoryId, TFunction<void()> OnDone)
{
	const FName Key(*NodeStoryKey(StoryId));
	const FStoryEntry* Entry = Game.Config.Stories.Find(Key);
	if (!Entry)
	{
		if (OnDone)
		{
			OnDone();
		}
		return;
	}
	if (!Game.Save.SeenStories.Contains(Key))
	{
		Game.Save.SeenStories.Add(Key);
		WriteSave();
	}
	ShowEntry(*Entry, MoveTemp(OnDone));
}

void UMetaSubsystem::ShowMessage(const FString& Title, const FString& Text, TFunction<void()> OnDone)
{
	FStoryEntry Entry;
	Entry.Title = Title;
	Entry.Text = Text;
	ShowEntry(Entry, MoveTemp(OnDone));
}

void UMetaSubsystem::ShowEntry(const FStoryEntry& Entry, TFunction<void()> OnDone)
{
	// 先把内容写好再切屏幕，界面重建时读到的才是新的
	Story = Entry;
	StoryPage = 0;
	StoryDone = MoveTemp(OnDone);
	ShowScreen(ECatScreen::Story);
}

void UMetaSubsystem::StoryContinue()
{
	// 多张图的剧情先一张张翻完
	if (StoryPage + 1 < Story.Images.Num())
	{
		++StoryPage;
		OnScreenChanged.Broadcast();
		return;
	}
	TFunction<void()> Done = MoveTemp(StoryDone);
	StoryDone = nullptr;
	if (Done)
	{
		Done();
	}
	else
	{
		ShowScreen(ECatScreen::Home);
	}
}

void UMetaSubsystem::ClickNode(FName NodeId)
{
	if (!Game.IsPlayable(NodeId))
	{
		return;
	}
	const FMapNode NodeCopy = *Game.FindNode(NodeId);
	ShowStory(NodeId, [this, NodeCopy]() { StartNode(NodeCopy); });
}

void UMetaSubsystem::StartNode(const FMapNode& Node)
{
	if (Node.Type == TEXT("chest") || Node.Type == TEXT("event"))
	{
		const int32 Amount = Game.RollSpecial(Node.Type, Random);
		Game.AddCoins(Amount);
		Game.MarkDone(Node.Id);
		WriteSave();
		const bool bShowTree = Game.Save.bTreeUnlocked && !Game.Save.bTreeUnlockShown;
		ShowMessage(Node.Type == TEXT("chest") ? TEXT("宝箱奖励") : TEXT("事件奖励"), FString::Printf(TEXT("获得 %d 元素碎片"), Amount), [this, bShowTree]()
		{
			if (bShowTree)
			{
				Game.Save.bTreeUnlockShown = true;
				WriteSave();
				ShowStory(TEXT("tree_unlock"), [this]() { ShowScreen(ECatScreen::Tree); });
			}
			else
			{
				ShowScreen(ECatScreen::Map);
			}
		});
		return;
	}

	const FLevelConfig* Level = GetBattles()->FindLevel(Node.Level);
	if (!Level)
	{
		UE_LOG(LogCat, Error, TEXT("节点 %s 没有关卡 %s"), *Node.Id.ToString(), *Node.Level.ToString());
		return;
	}
	if (Level->bHasCard && !Level->FixedCard.IsSet())
	{
		Deck = Game.DrawDeck(Random);
		DeckLevel = Node.Level;
		ShowScreen(ECatScreen::Deck);
		return;
	}
	StartLevel(Node.Level, TOptional<ECard>());
}

void UMetaSubsystem::ChooseCard(ECard Card)
{
	StartLevel(DeckLevel, Card);
}

void UMetaSubsystem::StartLevel(FName Level, TOptional<ECard> Chosen, int32 ForceSeed)
{
	const FLevelConfig* Config = GetBattles()->FindLevel(Level);
	if (!Config)
	{
		UE_LOG(LogCat, Warning, TEXT("没有关卡 %s"), *Level.ToString());
		return;
	}
	CurrentLevel = Level;
	CurrentCard = Chosen;
	bSettled = false;
	LastReward = FBattleReward();
	LastLoseShards = 0;
	FBattleSetup Setup;
	Setup.Seed = ForceSeed != 0 ? ForceSeed : Random.RandRange(1, MAX_int32 - 1);
	Game.FillSetup(Setup, *Config, Chosen);
	Screen = ECatScreen::Battle;
	PlayMusic(TEXT("BgmBattle"));
	GetBattles()->StartBattle(Level, Setup);
	OnScreenChanged.Broadcast();
}

void UMetaSubsystem::SettleBattle()
{
	FBattle* Battle = GetBattles()->GetBattle();
	if (bSettled || !Battle || Battle->GetState().Result == EBattleResult::Ongoing)
	{
		return;
	}
	bSettled = true;
	Game.RecordCodex(Battle->GetEvents(), Battle->GetState(), Battle->GetLevel());
	if (Battle->GetState().Result == EBattleResult::Win)
	{
		const FMapNode* Node = Game.FindNodeForLevel(CurrentLevel);
		bLastFirstClear = Node && !Game.IsDone(Node->Id);
		LastReward = Battle->ComputeReward(bLastFirstClear);
		Game.AddCoins(LastReward.Total);
		if (Node)
		{
			Game.MarkDone(Node->Id);
		}
	}
	else
	{
		// 输了也给碎片，按这一局杀死的敌人算（2026-11-19 试玩反馈：减轻挫败感、有途径变强）
		LastLoseShards = Battle->ComputeLoseShards();
		Game.AddCoins(LastLoseShards);
	}
	WriteSave();
}

void UMetaSubsystem::AfterResult()
{
	if (!Game.NextLinearLevel().IsNone())
	{
		GoToNextAfterProgress();
		return;
	}
	const FMapNode* Boss = Game.Config.Nodes.FindByPredicate([](const FMapNode& Node) { return Node.Type == TEXT("boss"); });
	if (Boss && Boss->Level == CurrentLevel && Game.IsDone(Boss->Id))
	{
		ShowMessage(TEXT("通关水大陆"), TEXT("水之龙倒下了。其他大陆还在路上。"), [this]() { ShowScreen(ECatScreen::Home); });
		return;
	}
	ShowScreen(Game.IsMapUnlocked() ? ECatScreen::Map : ECatScreen::Home);
}

void UMetaSubsystem::RetryBattle()
{
	StartLevel(CurrentLevel, CurrentCard);
}

void UMetaSubsystem::LeaveBattle()
{
	ShowScreen(Game.IsMapUnlocked() ? ECatScreen::Map : ECatScreen::Home);
}

void UMetaSubsystem::BuyTree(FName Id)
{
	if (Game.BuyTree(Id))
	{
		WriteSave();
		OnScreenChanged.Broadcast();
	}
}

void UMetaSubsystem::AddCoins(int32 Amount)
{
	Game.AddCoins(Amount);
	WriteSave();
	OnScreenChanged.Broadcast();
}

void UMetaSubsystem::ResetSave()
{
	// 删档重来（现场展示换人玩）。音量是这台机器的设置，保留
	const float Volume = Game.Save.Volume;
	bSettingsOpen = false;
	UGameplayStatics::DeleteGameInSlot(SaveSlot, 0);
	LoadSave();
	Game.Save.Volume = Volume;
	WriteSave();
	SetVolume(Volume);
	ShowScreen(ECatScreen::Title);
}

void UMetaSubsystem::OpenSettings(bool bInBattle)
{
	if (bSettingsOpen)
	{
		return;
	}
	bSettingsOpen = true;
	bSettingsInBattle = bInBattle;
	if (UBattleSubsystem* Battles = GetBattles())
	{
		bPausedBeforeSettings = Battles->IsPaused();
		Battles->SetPaused(true);
	}
	OnScreenChanged.Broadcast();
}

void UMetaSubsystem::CloseSettings()
{
	if (!bSettingsOpen)
	{
		return;
	}
	bSettingsOpen = false;
	WriteSave();
	if (bSettingsInBattle && Screen == ECatScreen::Battle)
	{
		GetBattles()->SetPaused(bPausedBeforeSettings);
	}
	OnScreenChanged.Broadcast();
}

void UMetaSubsystem::SetVolume(float Value)
{
	Game.Save.Volume = FMath::Clamp(Value, 0.f, 1.f);
	if (Music)
	{
		Music->SetVolumeMultiplier(FMath::Max(0.001f, Game.Save.Volume));
	}
}

