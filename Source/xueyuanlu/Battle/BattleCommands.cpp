// 控制台命令：S2 用它开局、操作、看棋盘。

#include "Battle/BattleSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Meta/MetaSubsystem.h"
#include "View/BattleView.h"

namespace
{
	UBattleSubsystem* GetSubsystem(UWorld* World)
	{
		UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
		UBattleSubsystem* Subsystem = Instance ? Instance->GetSubsystem<UBattleSubsystem>() : nullptr;
		if (!Subsystem)
		{
			UE_LOG(LogCat, Warning, TEXT("这个命令要在游戏运行时用"));
		}
		return Subsystem;
	}

	bool ReadCell(const TArray<FString>& Args, int32 Index, FCell& Out)
	{
		if (!Args.IsValidIndex(Index + 1))
		{
			return false;
		}
		Out = FCell{ FCString::Atoi(*Args[Index]), FCString::Atoi(*Args[Index + 1]) };
		return true;
	}

	using FHandler = TFunction<void(UBattleSubsystem&, const TArray<FString>&)>;

	FConsoleCommandWithWorldAndArgsDelegate Bind(FHandler Handler)
	{
		return FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([Handler](const TArray<FString>& Args, UWorld* World)
		{
			if (UBattleSubsystem* Subsystem = GetSubsystem(World))
			{
				Handler(*Subsystem, Args);
			}
		});
	}

	void MoveOrAttack(UBattleSubsystem& Subsystem, const TArray<FString>& Args, EBattleCommand Type)
	{
		FBattleCommand Command;
		Command.Type = Type;
		if (ReadCell(Args, 0, Command.A) && ReadCell(Args, 2, Command.B))
		{
			Subsystem.ApplyCommand(Command);
		}
		else
		{
			UE_LOG(LogCat, Warning, TEXT("用法：列 行 目标列 目标行"));
		}
	}

	FAutoConsoleCommandWithWorldAndArgs StartCmd(TEXT("Cat.Start"), TEXT("开一局：Cat.Start <关卡> [种子]。关卡是 b1~b10、elite、b12、boss"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		if (Args.Num() < 1)
		{
			UE_LOG(LogCat, Warning, TEXT("用法：Cat.Start <关卡> [种子]"));
			return;
		}
		Subsystem.StartBattle(FName(*Args[0]), Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 1);
	}));

	FAutoConsoleCommandWithWorldAndArgs PauseCmd(TEXT("Cat.Pause"), TEXT("暂停或继续时间"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>&)
	{
		Subsystem.SetPaused(!Subsystem.IsPaused());
		UE_LOG(LogCat, Display, TEXT("%s"), Subsystem.IsPaused() ? TEXT("已暂停") : TEXT("继续"));
	}));

	FAutoConsoleCommandWithWorldAndArgs StepCmd(TEXT("Cat.Step"), TEXT("手动推进：Cat.Step [步数]"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		Subsystem.StepBattle(Args.Num() > 0 ? FCString::Atoi(*Args[0]) : 1);
	}));

	FAutoConsoleCommandWithWorldAndArgs DumpCmd(TEXT("Cat.Dump"), TEXT("打印文字棋盘和双方状态"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>&)
	{
		Subsystem.LogDump();
	}));

	FAutoConsoleCommandWithWorldAndArgs MoveCmd(TEXT("Cat.Move"), TEXT("走位或合成：Cat.Move 列 行 目标列 目标行"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		MoveOrAttack(Subsystem, Args, EBattleCommand::Move);
	}));

	FAutoConsoleCommandWithWorldAndArgs AttackCmd(TEXT("Cat.Attack"), TEXT("手动攻击：Cat.Attack 列 行 目标列 目标行"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		MoveOrAttack(Subsystem, Args, EBattleCommand::Attack);
	}));

	FAutoConsoleCommandWithWorldAndArgs DeployCmd(TEXT("Cat.Deploy"), TEXT("部署：Cat.Deploy 槽位 列 行"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		FBattleCommand Command;
		Command.Type = EBattleCommand::Deploy;
		if (Args.Num() >= 3 && ReadCell(Args, 1, Command.A))
		{
			Command.Slot = FCString::Atoi(*Args[0]);
			Subsystem.ApplyCommand(Command);
		}
		else
		{
			UE_LOG(LogCat, Warning, TEXT("用法：Cat.Deploy 槽位 列 行"));
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs CardCmd(TEXT("Cat.Card"), TEXT("用卡：Cat.Card water|high|lava|grass|rift|swap 列 行 [列2 行2]"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		FBattleCommand Command;
		Command.Type = EBattleCommand::PlayCard;
		const TOptional<ECard> Card = Args.Num() > 0 ? CatData::ParseCard(Args[0]) : TOptional<ECard>();
		if (Card.IsSet() && ReadCell(Args, 1, Command.A))
		{
			Command.Card = Card.GetValue();
			ReadCell(Args, 3, Command.B);
			Subsystem.ApplyCommand(Command);
		}
		else
		{
			UE_LOG(LogCat, Warning, TEXT("用法：Cat.Card 卡名 列 行 [列2 行2]"));
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs RedeemCmd(TEXT("Cat.Redeem"), TEXT("魔法石换猫：Cat.Redeem fire|wind|water [elite]"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		FBattleCommand Command;
		Command.Type = EBattleCommand::RedeemCat;
		const TOptional<EElement> Element = Args.Num() > 0 ? CatData::ParseElement(Args[0]) : TOptional<EElement>();
		if (Element.IsSet())
		{
			Command.Element = Element.GetValue();
			Command.bFlag = Args.Num() > 1 && Args[1] == TEXT("elite");
			Subsystem.ApplyCommand(Command);
		}
		else
		{
			UE_LOG(LogCat, Warning, TEXT("用法：Cat.Redeem fire|wind|water [elite]"));
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs UpgradeCmd(TEXT("Cat.Upgrade"), TEXT("升级我方大本营"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>&)
	{
		FBattleCommand Command;
		Command.Type = EBattleCommand::UpgradeBase;
		Subsystem.ApplyCommand(Command);
	}));

	FAutoConsoleCommandWithWorldAndArgs UndoCmd(TEXT("Cat.Undo"), TEXT("撤回上一次操作，整局回到操作前"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>&)
	{
		FBattleCommand Command;
		Command.Type = EBattleCommand::Undo;
		Subsystem.ApplyCommand(Command);
	}));

	FAutoConsoleCommandWithWorldAndArgs GmCmd(TEXT("Cat.Gm"), TEXT("GM：Cat.Gm auto 0|1、pausefull 0|1、basespeed 数值、win、lose、release、cards [次数]（重开本局并给全部手牌）"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		const FString Key = Args.Num() > 0 ? Args[0] : FString();
		const int32 Value = Args.Num() > 1 ? FCString::Atoi(*Args[1]) : 0;
		FBattleCommand Command;
		if (Key == TEXT("auto"))
		{
			Command.Type = EBattleCommand::SetAutoAttack;
			Command.bFlag = Value != 0;
		}
		else if (Key == TEXT("pausefull"))
		{
			Command.Type = EBattleCommand::SetPauseOnFull;
			Command.bFlag = Value != 0;
		}
		else if (Key == TEXT("basespeed"))
		{
			Command.Type = EBattleCommand::SetBaseSpeed;
			Command.Value = Value;
		}
		else if (Key == TEXT("win"))
		{
			Command.Type = EBattleCommand::ForceWin;
		}
		else if (Key == TEXT("lose"))
		{
			Command.Type = EBattleCommand::ForceLose;
		}
		else if (Key == TEXT("fish"))
		{
			Command.Type = EBattleCommand::GiveFish;
			Command.Value = Value;
		}
		else if (Key == TEXT("release"))
		{
			Command.Type = EBattleCommand::ReleaseGuide;
		}
		else if (Key == TEXT("cards"))
		{
			Subsystem.GiveAllCards(Args.Num() > 1 ? Value : 3);
			return;
		}
		else
		{
			UE_LOG(LogCat, Warning, TEXT("不认识的 GM 项：%s"), *Key);
			return;
		}
		Subsystem.ApplyCommand(Command);
	}));

	FAutoConsoleCommandWithWorldAndArgs ClickCmd(TEXT("Cat.Click"), TEXT("模拟点一个格子，走和鼠标一样的点选流程：Cat.Click 列 行"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ABattleView* View = Cast<ABattleView>(UGameplayStatics::GetActorOfClass(World, ABattleView::StaticClass()));
		FCell Cell;
		if (View && ReadCell(Args, 0, Cell))
		{
			View->ClickCell(Cell);
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs MetaCmd(TEXT("Cat.Meta"), TEXT("局外操作：start（标题页开始）、story <剧情Id>（直接看某段剧情，看完回主页）、continue、node <节点>、buy <成长树>、pick <卡>、screen title|home|map|tree|codex|book|gm、result、coins <数>、level <关卡>（直接进关）、reset、dump"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		UGameInstance* Instance = World ? World->GetGameInstance() : nullptr;
		UMetaSubsystem* Meta = Instance ? Instance->GetSubsystem<UMetaSubsystem>() : nullptr;
		if (!Meta || Args.Num() < 1)
		{
			return;
		}
		const FString Key = Args[0];
		const FString Value = Args.Num() > 1 ? Args[1] : FString();
		if (Key == TEXT("start"))
		{
			Meta->StartFromTitle();
		}
		else if (Key == TEXT("story"))
		{
			Meta->ShowStory(FName(*Value), [Meta]() { Meta->ShowScreen(ECatScreen::Home); });
		}
		else if (Key == TEXT("continue"))
		{
			Meta->StoryContinue();
		}
		else if (Key == TEXT("node"))
		{
			Meta->ClickNode(FName(*Value));
		}
		else if (Key == TEXT("buy"))
		{
			Meta->BuyTree(FName(*Value));
		}
		else if (Key == TEXT("pick"))
		{
			if (const TOptional<ECard> Card = CatData::ParseCard(Value))
			{
				Meta->ChooseCard(Card.GetValue());
			}
		}
		else if (Key == TEXT("result"))
		{
			Meta->SettleBattle();
			Meta->AfterResult();
		}
		else if (Key == TEXT("coins"))
		{
			Meta->AddCoins(FCString::Atoi(*Value));
		}
		else if (Key == TEXT("reset"))
		{
			Meta->ResetSave();
		}
		else if (Key == TEXT("level"))
		{
			// 直接进某一关（不看剧情、不管解锁），核对界面用
			Meta->StartLevel(FName(*Value), TOptional<ECard>(ECard::Rift));
		}
		else if (Key == TEXT("settings"))
		{
			Meta->OpenSettings(Meta->GetScreen() == ECatScreen::Battle);
		}
		else if (Key == TEXT("close"))
		{
			Meta->CloseSettings();
		}
		else if (Key == TEXT("screen"))
		{
			Meta->ShowScreen(Value == TEXT("map") ? ECatScreen::Map : (Value == TEXT("tree") ? ECatScreen::Tree : (Value == TEXT("codex") ? ECatScreen::Codex : (Value == TEXT("gm") ? ECatScreen::Gm : (Value == TEXT("title") ? ECatScreen::Title : (Value == TEXT("book") ? ECatScreen::Book : ECatScreen::Home))))));
		}
		const FMetaSave& Save = Meta->GetGame().Save;
		TArray<FString> Done;
		for (const FName& Name : Save.Done)
		{
			Done.Add(Name.ToString());
		}
		UE_LOG(LogCat, Display, TEXT("META screen=%d coins=%d tree=%d codex=%d treeUnlocked=%d done=[%s] story=%s"), (int32)Meta->GetScreen(), Save.Coins, Save.TreeOwned.Num(), Save.Codex.Num(), Save.bTreeUnlocked ? 1 : 0, *FString::Join(Done, TEXT(",")), *Meta->GetStory().Title);
	}));

	FAutoConsoleCommandWithWorldAndArgs CameraCmd(TEXT("Cat.Camera"), TEXT("调试：把相机固定在偏移上，Cat.Camera 横 纵（-1~1）；不带参数恢复跟随鼠标"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (ABattleView* View = Cast<ABattleView>(UGameplayStatics::GetActorOfClass(World, ABattleView::StaticClass())))
		{
			if (Args.Num() >= 2)
			{
				View->CameraOverride = FVector2D(FCString::Atod(*Args[0]), FCString::Atod(*Args[1]));
			}
			else
			{
				View->CameraOverride.Reset();
			}
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs SelectCmd(TEXT("Cat.Select"), TEXT("模拟点界面：Cat.Select belt 槽位，或 Cat.Select card 卡名"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ABattleView* View = Cast<ABattleView>(UGameplayStatics::GetActorOfClass(World, ABattleView::StaticClass()));
		if (!View || Args.Num() < 2)
		{
			return;
		}
		if (Args[0] == TEXT("belt"))
		{
			View->SelectBelt(FCString::Atoi(*Args[1]));
		}
		else if (const TOptional<ECard> Card = CatData::ParseCard(Args[1]))
		{
			View->BeginCard(Card.GetValue());
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs ClickScreenCmd(TEXT("Cat.ClickScreen"), TEXT("模拟鼠标点屏幕，核对拾取：Cat.ClickScreen 横向比例 纵向比例（0~1）"), FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		ABattleView* View = Cast<ABattleView>(UGameplayStatics::GetActorOfClass(World, ABattleView::StaticClass()));
		APlayerController* Controller = UGameplayStatics::GetPlayerController(World, 0);
		if (!View || !Controller || Args.Num() < 2)
		{
			return;
		}
		int32 Width = 0, Height = 0;
		Controller->GetViewportSize(Width, Height);
		FVector Origin, Direction;
		const FVector2D Mouse(FCString::Atof(*Args[0]) * Width, FCString::Atof(*Args[1]) * Height);
		if (Controller->DeprojectScreenPositionToWorld(Mouse.X, Mouse.Y, Origin, Direction) && Direction.Z < 0.0)
		{
			const FVector Hit = Origin + Direction * (-Origin.Z / Direction.Z);
			const FCell Cell = View->WorldToCell(Hit);
			// 和鼠标走同一条拾取流程（按单位的图、城堡的图找）
			View->ClickScreen(Mouse, Hit, Controller);
			const FUnit* Selected = View->GetSelect() == EBattleSelect::Unit && View->GetBattle() ? View->GetBattle()->FindUnit(View->GetSelectedUnit()) : nullptr;
			UE_LOG(LogCat, Display, TEXT("点到地面第 %d 列第 %d 行；选中：%s"), Cell.Col, Cell.Row, Selected ? *FString::Printf(TEXT("单位 %d（%d,%d）"), Selected->Id, Selected->Col, Selected->Row) : TEXT("无"));
		}
	}));

	FAutoConsoleCommandWithWorldAndArgs SimCmd(TEXT("Cat.Sim"), TEXT("不开画面跑完：Cat.Sim <关卡> <种子> <步数> [quiet] [bot]。解除引导；不带 bot 时自动攻击、我方不走位，带 bot 时由机器人操作我方"), Bind([](UBattleSubsystem& Subsystem, const TArray<FString>& Args)
	{
		if (Args.Num() < 3)
		{
			UE_LOG(LogCat, Warning, TEXT("用法：Cat.Sim <关卡> <种子> <步数> [quiet]"));
			return;
		}
		Subsystem.Simulate(FName(*Args[0]), FCString::Atoi(*Args[1]), FCString::Atoi(*Args[2]), Args.Contains(TEXT("quiet")), Args.Contains(TEXT("bot")));
	}));
}
