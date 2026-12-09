#include "View/BattleWidget.h"

#include "Battle.h"
#include "Battle/BattleSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Meta/MetaSubsystem.h"
#include "View/BattlePlayerController.h"
#include "View/BattleView.h"
#include "View/CatUiStyle.h"

namespace
{
	// 位置都是画布坐标（3840×2160 的关卡 PSD）。
	// 颜色不能在这里拷 CatUi 的常量：不同文件的全局变量初始化先后没保证，拷到的可能是全 0（透明）
	const FLinearColor PanelColor = FLinearColor::White;
	const FLinearColor SelectedTint(1.f, 0.82f, 0.55f, 1.f);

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

	FLinearColor ElementColor(EElement Element)
	{
		switch (Element)
		{
		case EElement::Fire: return FLinearColor::FromSRGBColor(FColor(0xE2, 0x4B, 0x4A));
		case EElement::Wind: return FLinearColor::FromSRGBColor(FColor(0x7C, 0xB3, 0x42));
		case EElement::Water: return FLinearColor::FromSRGBColor(FColor(0x42, 0xA5, 0xF5));
		default: return FLinearColor::White;
		}
	}

	FButtonStyle FlatStyle(UTexture2D* Texture, const FLinearColor& Tint)
	{
		FSlateBrush Brush;
		Brush.DrawAs = Texture ? ESlateBrushDrawType::Image : ESlateBrushDrawType::Box;
		Brush.SetResourceObject(Texture);
		if (Texture)
		{
			Brush.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
		}
		FButtonStyle Style;
		Brush.TintColor = Tint;
		Style.SetNormal(Brush);
		Brush.TintColor = Tint * FLinearColor(1.25f, 1.25f, 1.25f, 1.f);
		Style.SetHovered(Brush);
		Brush.TintColor = Tint * FLinearColor(0.75f, 0.75f, 0.75f, 1.f);
		Style.SetPressed(Brush);
		Brush.TintColor = Tint * FLinearColor(0.45f, 0.45f, 0.45f, 0.6f);
		Style.SetDisabled(Brush);
		return Style;
	}
}

UBattleSubsystem* UBattleWidget::GetSubsystem() const
{
	UGameInstance* Instance = GetGameInstance();
	return Instance ? Instance->GetSubsystem<UBattleSubsystem>() : nullptr;
}

ABattleView* UBattleWidget::GetView() const
{
	ABattlePlayerController* Controller = Cast<ABattlePlayerController>(GetOwningPlayer());
	return Controller ? Controller->GetView() : nullptr;
}

TSharedRef<SWidget> UBattleWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		Root->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	return Super::RebuildWidget();
}

UCanvasPanelSlot* UBattleWidget::Place(UWidget* Widget, double X, double Y, double W, double H)
{
	UCanvasPanelSlot* ItemSlot = Root->AddChildToCanvas(Widget);
	const FVector2D Min((X - ViewOrigin.X) / ViewSize.X, (Y - ViewOrigin.Y) / ViewSize.Y);
	const FVector2D Max((X + W - ViewOrigin.X) / ViewSize.X, (Y + H - ViewOrigin.Y) / ViewSize.Y);
	ItemSlot->SetAnchors(FAnchors(Min.X, Min.Y, Max.X, Max.Y));
	ItemSlot->SetOffsets(FMargin(0.f));
	return ItemSlot;
}

void UBattleWidget::MoveTo(UWidget* Widget, double X, double Y, double W, double H)
{
	if (UCanvasPanelSlot* ItemSlot = Cast<UCanvasPanelSlot>(Widget->Slot))
	{
		const FVector2D Min((X - ViewOrigin.X) / ViewSize.X, (Y - ViewOrigin.Y) / ViewSize.Y);
		const FVector2D Max((X + W - ViewOrigin.X) / ViewSize.X, (Y + H - ViewOrigin.Y) / ViewSize.Y);
		ItemSlot->SetAnchors(FAnchors(Min.X, Min.Y, Max.X, Max.Y));
	}
}

void UBattleWidget::BindClick(UButton* Button, TFunction<void()> OnClick)
{
	UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
	Handler->Handler = MoveTemp(OnClick);
	ClickHandlers.Add(Handler);
	Button->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
	FxHandlers.Add(CatUi::AddFx(Button, this));
}

void UBattleWidget::ShowToast(const FString& Message)
{
	if (!ToastText)
	{
		return;
	}
	ToastText->SetText(FText::FromString(Message));
	ToastLeft = CatUi::ToastSeconds;
}

UButton* UBattleWidget::MakeArtButton(FName Layer, TFunction<void()> OnClick)
{
	FBattleArt const& Art = GetView()->GetArt();
	const FArtLayer* Info = Art.FindLayer(Layer);
	if (!Info)
	{
		return nullptr;
	}
	const FString Path = FString::Printf(TEXT("/Game/Art/Level/T_%s.T_%s"), *Layer.ToString(), *Layer.ToString());
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetStyle(FlatStyle(LoadObject<UTexture2D>(nullptr, *Path), FLinearColor::White));
	Place(Button, Info->Pos.X, Info->Pos.Y, Info->Size.X, Info->Size.Y);
	BindClick(Button, MoveTemp(OnClick));
	return Button;
}

UTextBlock* UBattleWidget::MakeText(double X, double Y, double W, double H, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(CatUi::Font(FontSize));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetAutoWrapText(true);
	Text->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(Text, X, Y, W, H);
	return Text;
}

UButton* UBattleWidget::MakeTextButton(double X, double Y, double W, double H, const FString& Label, const FLinearColor& Color, TFunction<void()> OnClick, UTextBlock** OutText)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Button->SetStyle(CatUi::PaperButton());
	Button->SetBackgroundColor(Color);
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(CatUi::Font(14));
	Text->SetColorAndOpacity(FSlateColor(CatUi::Ink));
	Text->SetJustification(ETextJustify::Center);
	Text->SetText(FText::FromString(Label));
	Button->AddChild(Text);
	Place(Button, X, Y, W, H);
	BindClick(Button, MoveTemp(OnClick));
	if (OutText)
	{
		*OutText = Text;
	}
	return Button;
}

UImage* UBattleWidget::MakeImage(UTexture2D* Texture, double X, double Y, double W, double H)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (Texture)
	{
		Image->SetBrushFromTexture(Texture);
	}
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	Place(Image, X, Y, W, H);
	return Image;
}

void UBattleWidget::SendCommand(EBattleCommand Type)
{
	FBattleCommand Command;
	Command.Type = Type;
	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->ApplyCommand(Command);
	}
}

void UBattleWidget::Redeem(EElement Element)
{
	FBattleCommand Command;
	Command.Type = EBattleCommand::RedeemCat;
	Command.Element = Element;
	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		Subsystem->ApplyCommand(Command);
	}
}

void UBattleWidget::RestartLevel()
{
	if (UMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaSubsystem>())
	{
		Meta->RetryBattle();
	}
}

void UBattleWidget::ChangeLevel(int32 Delta)
{
	UBattleSubsystem* Subsystem = GetSubsystem();
	FBattle* Battle = Subsystem ? Subsystem->GetBattle() : nullptr;
	if (!Battle)
	{
		return;
	}
	const TArray<FName>& Order = Subsystem->GetLevelOrder();
	const int32 Index = Order.IndexOfByKey(Battle->GetLevel().Id);
	const int32 Next = FMath::Clamp(Index + Delta, 0, Order.Num() - 1);
	if (UMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaSubsystem>())
	{
		Meta->StartLevel(Order[Next], TOptional<ECard>(ECard::Rift));
	}
}

void UBattleWidget::BuildGm()
{
	const double X = 480.0, W = 300.0, H = 70.0;
	double Y = 760.0;
	const FLinearColor Color(0.8f, 0.8f, 0.85f);
	const auto Add = [&](const FString& Label, TFunction<void()> OnClick)
	{
		UButton* Button = MakeTextButton(X, Y, W, H, Label, Color, MoveTemp(OnClick));
		GmWidgets.Add(Button);
		Y += H + 6.0;
	};
	const auto Toggle = [this](EBattleCommand Type, bool bCurrent)
	{
		FBattleCommand Command;
		Command.Type = Type;
		Command.bFlag = !bCurrent;
		if (UBattleSubsystem* Subsystem = GetSubsystem())
		{
			Subsystem->ApplyCommand(Command);
		}
	};
	Add(TEXT("自动 / 手动攻击"), [this, Toggle]()
	{
		if (FBattle* Battle = GetSubsystem()->GetBattle())
		{
			Toggle(EBattleCommand::SetAutoAttack, Battle->GetState().bAutoAttack);
		}
	});
	Add(TEXT("我方满条暂停"), [this, Toggle]()
	{
		if (FBattle* Battle = GetSubsystem()->GetBattle())
		{
			Toggle(EBattleCommand::SetPauseOnFull, Battle->GetState().bPauseOnPlayerFull);
		}
	});
	Add(TEXT("强制胜利"), [this]() { SendCommand(EBattleCommand::ForceWin); });
	Add(TEXT("强制失败"), [this]() { SendCommand(EBattleCommand::ForceLose); });
	Add(TEXT("上一关"), [this]() { ChangeLevel(-1); });
	Add(TEXT("下一关"), [this]() { ChangeLevel(1); });
	Add(TEXT("给全部地形卡"), [this]() { GetSubsystem()->GiveAllCards(3); });

	GmState = MakeText(X, Y, W, 120.0, 11, FLinearColor::White);
	GmWidgets.Add(GmState);
	for (UWidget* Widget : GmWidgets)
	{
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UBattleWidget::Build()
{
	ABattleView* View = GetView();
	const FBattleArt& Art = View->GetArt();
	ViewSize = Art.ViewSize;
	ViewOrigin = Art.Center - Art.ViewSize * 0.5;

	// 地形卡：用不了时说原因，不再不响应
	const auto TryCard = [this, View](ECard Card)
	{
		FBattle* Battle = GetSubsystem()->GetBattle();
		if (!Battle)
		{
			return;
		}
		if (!Battle->GetLevel().bHasCard)
		{
			ShowToast(TEXT("这一关还不能用地形卡"));
		}
		else if (!Battle->GetSetup().Hand.Contains(Card))
		{
			ShowToast(TEXT("手上没有这张卡"));
		}
		else if (Battle->GetState().CardUses <= 0)
		{
			ShowToast(TEXT("没有用卡次数了"));
		}
		else
		{
			View->BeginCard(Card);
		}
	};
	const auto AddCard = [this, TryCard](FName Layer, ECard Card)
	{
		if (UButton* Button = MakeArtButton(Layer, [TryCard, Card]() { TryCard(Card); }))
		{
			CardButtons.Add((uint8)Card, Button);
		}
	};
	AddCard(TEXT("BtnLava"), ECard::Lava);
	AddCard(TEXT("BtnRift"), ECard::Rift);
	AddCard(TEXT("BtnGrass"), ECard::Grass);
	AddCard(TEXT("BtnWater"), ECard::Water);
	AddCard(TEXT("BtnHigh"), ECard::High);
	// 位置都从 UiLayout.csv 读（space=battle 是关卡画布坐标，result 是屏幕比例），由 Tools/Art/extract_meta_art.py 按美术算出来
	const auto Rect = [&Art](const TCHAR* Id) { const FUiRect* Found = Art.Ui.Find(Id); return Found ? *Found : FUiRect(); };
	const auto PlaceAt = [this](UWidget* Widget, const FUiRect& R) { Place(Widget, R.Pos.X, R.Pos.Y, R.Size.X, R.Size.Y); };

	// 交换卡：没有美术图，借一张书签图染成暖色、写上字；只有手上有交换卡时才显示
	{
		const FUiRect R = Rect(TEXT("BattleSwap"));
		UButton* Swap = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Swap->SetStyle(CatUi::ImageButton(CatUi::Texture(TEXT("Level"), TEXT("BtnWater"))));
		Swap->SetBackgroundColor(FLinearColor(1.f, 0.78f, 0.5f, 1.f));
		UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		Label->SetFont(CatUi::Font(18));
		Label->SetColorAndOpacity(FSlateColor(CatUi::Ink));
		Label->SetText(FText::FromString(TEXT("交换")));
		Swap->AddChild(Label);
		PlaceAt(Swap, R);
		BindClick(Swap, [TryCard]() { TryCard(ECard::Swap); });
		CardButtons.Add((uint8)ECard::Swap, Swap);
	}

	MakeArtButton(TEXT("BtnPause"), [this]()
	{
		GetGameInstance()->GetSubsystem<UMetaSubsystem>()->OpenSettings(true);
	});
	UndoButton = MakeArtButton(TEXT("BtnUndo"), [this]() { SendCommand(EBattleCommand::Undo); });

	UTexture2D* Paper = CatUi::Texture(TEXT("UI"), TEXT("StoryCaption"));
	// 左上信息页：直接画在美术的纸上，图标加数字，不写字（策划要求游戏里尽量不出现文字）
	{
		const FUiRect R = Rect(TEXT("BattleInfo"));
		MakeImage(CatUi::Texture(TEXT("UI"), TEXT("ResultStone")), R.Pos.X, R.Pos.Y, 100.0, 100.0);
		InfoText = MakeText(R.Pos.X + 115.0, R.Pos.Y + 18.0, R.Size.X - 115.0, 90.0, 27, CatUi::Ink);
		CardIcon = MakeImage(CatUi::Texture(TEXT("Level"), TEXT("BtnRift")), R.Pos.X + 10.0, R.Pos.Y + 125.0, 80.0, 88.0);
		CardText = MakeText(R.Pos.X + 115.0, R.Pos.Y + 135.0, R.Size.X - 115.0, 90.0, 27, CatUi::Ink);
	}
	// 右下信息页左边一列：选中单位的信息
	{
		const FUiRect R = Rect(TEXT("BattleUnit"));
		UnitText = MakeText(R.Pos.X, R.Pos.Y, R.Size.X, R.Size.Y, 18, CatUi::Ink);
	}
	// 操作提示：书下面，不加底，字带浅色描边
	{
		const FUiRect R = Rect(TEXT("BattleHint"));
		HintText = MakeText(R.Pos.X, R.Pos.Y, R.Size.X, R.Size.Y, 18, CatUi::Ink);
		FSlateFontInfo Font = HintText->GetFont();
		Font.OutlineSettings.OutlineSize = 3;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.96f, 0.93f, 0.86f, 0.95f);
		HintText->SetFont(Font);
		HintText->SetJustification(ETextJustify::Center);
	}

	// 传送带：美术的三格图（转成竖的）做底，格子里只放猫的图，不写字；选中的格子垫一层暖色
	{
		const FUiRect Strip = Rect(TEXT("BattleBeltStrip"));
		BeltStrip = MakeImage(CatUi::Texture(TEXT("UI"), TEXT("BeltStrip")), Strip.Pos.X, Strip.Pos.Y, Strip.Size.X, Strip.Size.Y);
	}
	for (int32 ItemSlot = 0; ItemSlot < 3; ++ItemSlot)
	{
		const FUiRect R = Rect(*FString::Printf(TEXT("BattleBelt%d"), ItemSlot));
		UImage* Glow = MakeImage(nullptr, R.Pos.X + 14.0, R.Pos.Y + 14.0, R.Size.X - 28.0, R.Size.Y - 28.0);
		Glow->SetColorAndOpacity(FLinearColor(1.f, 0.75f, 0.3f, 0.45f));
		BeltGlows.Add(Glow);
		const double Pad = 22.0;
		BeltImages.Add(MakeImage(nullptr, R.Pos.X + Pad, R.Pos.Y + Pad, R.Size.X - Pad * 2.0, R.Size.Y - Pad * 2.0));
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->SetStyle(CatUi::EmptyButton());
		Place(Button, R.Pos.X, R.Pos.Y, R.Size.X, R.Size.Y);
		BindClick(Button, [this, View, ItemSlot]()
		{
			FBattle* Battle = GetSubsystem()->GetBattle();
			if (Battle && !Battle->GetState().PlayerBelt.IsValidIndex(ItemSlot))
			{
				ShowToast(TEXT("传送带这一格还没有猫"));
				return;
			}
			View->SelectBelt(ItemSlot);
		});
		BeltButtons.Add(Button);
	}

	// 召唤按钮：美术给的一组图标，位置在 UiLayout.csv。右下角的小数字是要花的魔法石。
	const auto Summon = [this, &Art](FName Id, TFunction<void()> OnClick, int32 Cost) -> UButton*
	{
		const FUiRect* SummonRect = Art.Ui.Find(Id);
		if (!SummonRect)
		{
			return nullptr;
		}
		UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Button->SetStyle(CatUi::ImageButton(CatUi::Texture(TEXT("UI"), Id.ToString())));
		Place(Button, SummonRect->Pos.X, SummonRect->Pos.Y, SummonRect->Size.X, SummonRect->Size.Y);
		BindClick(Button, MoveTemp(OnClick));
		// 花费数字放进按钮里，跟着按钮显示隐藏
		UTextBlock* CostText = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Font = CatUi::Font(18);
		Font.OutlineSettings.OutlineSize = 2;
		Font.OutlineSettings.OutlineColor = FLinearColor(0.96f, 0.93f, 0.86f, 1.f);
		CostText->SetFont(Font);
		CostText->SetColorAndOpacity(FSlateColor(CatUi::Ink));
		CostText->SetText(FText::AsNumber(Cost));
		if (UButtonSlot* TextSlot = Cast<UButtonSlot>(Button->AddChild(CostText)))
		{
			TextSlot->SetHorizontalAlignment(HAlign_Right);
			TextSlot->SetVerticalAlignment(VAlign_Bottom);
		}
		return Button;
	};
	const FRulesConfig& RulesForCost = GetSubsystem()->GetBattle()->GetRules();
	RedeemButtons.Add(Summon(TEXT("SummonFire"), [this]() { Redeem(EElement::Fire); }, RulesForCost.CatCost));
	RedeemButtons.Add(Summon(TEXT("SummonWind"), [this]() { Redeem(EElement::Wind); }, RulesForCost.CatCost));
	RedeemButtons.Add(Summon(TEXT("SummonWater"), [this]() { Redeem(EElement::Water); }, RulesForCost.CatCost));
	RedeemButtons.RemoveAll([](const TObjectPtr<UButton>& Button) { return Button == nullptr; });
	UpgradeButton = Summon(TEXT("SummonUpgrade"), [this]() { SendCommand(EBattleCommand::UpgradeBase); }, RulesForCost.UpgradeCost);

#if !UE_BUILD_SHIPPING
	// 开发版截宣传片画面时带 -CatClean，不显示 GM
	if (!FParse::Param(FCommandLine::Get(), TEXT("CatClean")))
	{
		// GM 只在开发版里有，正式包隐藏
		MakeTextButton(470.0, 690.0, 110.0, 60.0, TEXT("GM"), FLinearColor(0.7f, 0.7f, 0.75f), [this]()
		{
			bGmOpen = !bGmOpen;
			for (UWidget* Widget : GmWidgets)
			{
				Widget->SetVisibility(bGmOpen ? (Widget == GmState ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible) : ESlateVisibility::Collapsed);
			}
		});
	}
#endif
	BuildGm();

	// 胜负：照美术的结算页（结算页.psd），尽量不出文字：赢了是胜利猫、星星、魔法石和碎片的数、「继续」；
	// 输了是失败猫、「重来」（设置页的重开）、「回家」（设置页的回家）。位置在 UiLayout.csv 的 result（屏幕比例）
	{
		const auto Screen = [this](const FUiRect& R, double& X, double& Y, double& W, double& H)
		{
			X = ViewOrigin.X + R.Pos.X * ViewSize.X;
			Y = ViewOrigin.Y + R.Pos.Y * ViewSize.Y;
			W = R.Size.X * ViewSize.X;
			H = R.Size.Y * ViewSize.Y;
		};
		double X, Y, W, H;
		UButton* Blocker = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Blocker->SetStyle(CatUi::EmptyButton());
		Place(Blocker, 0.0, 0.0, 3840.0, 2160.0);
		ResultWidgets.Add(Blocker);
		UImage* Dim = MakeImage(nullptr, 0.0, 0.0, 3840.0, 2160.0);
		Dim->SetColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.45f));
		ResultWidgets.Add(Dim);
		const auto Picture = [&](const TCHAR* Id, TArray<TObjectPtr<UWidget>>* Group) -> UImage*
		{
			Screen(Rect(Id), X, Y, W, H);
			UImage* Image = MakeImage(CatUi::Texture(TEXT("UI"), Id), X, Y, W, H);
			ResultWidgets.Add(Image);
			if (Group)
			{
				Group->Add(Image);
			}
			return Image;
		};
		Picture(TEXT("ResultBg"), nullptr);
		Picture(TEXT("ResultCatWin"), &WinWidgets);
		Picture(TEXT("ResultCatLose"), &LoseWidgets);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			Screen(Rect(*FString::Printf(TEXT("ResultStar%d"), Index)), X, Y, W, H);
			UImage* Star = MakeImage(nullptr, X, Y, W, H);
			ResultWidgets.Add(Star);
			WinWidgets.Add(Star);
			StarImages.Add(Star);
		}
		Picture(TEXT("ResultStone"), &WinWidgets);
		Picture(TEXT("ResultCoin"), &WinWidgets);
		// 数字照美术的「数值示例」：粉色、大字
		const FLinearColor Pink(0.93f, 0.2f, 0.42f, 1.f);
		// 星星、魔法石两行前面的粉色竖线（2026-11-19 试玩反馈的示意图），表示这两行加起来是下面的碎片
		{
			Screen(Rect(TEXT("ResultBar")), X, Y, W, H);
			UImage* Bar = MakeImage(nullptr, X, Y, W, H);
			Bar->SetColorAndOpacity(Pink);
			ResultWidgets.Add(Bar);
			WinWidgets.Add(Bar);
		}
		const auto Number = [&](const TCHAR* Id, int32 Size) -> UTextBlock*
		{
			Screen(Rect(Id), X, Y, W, H);
			UTextBlock* Text = MakeText(X, Y, W, H, Size, Pink);
			ResultWidgets.Add(Text);
			WinWidgets.Add(Text);
			return Text;
		};
		StoneText = Number(TEXT("ResultStoneText"), 30);
		CoinText = Number(TEXT("ResultCoinText"), 54);
		ResultText = Number(TEXT("ResultFormula"), 30);
		ResultTitle = nullptr;
		// 输了：碎片图标和本局杀敌换来的数
		{
			Screen(Rect(TEXT("ResultLoseCoin")), X, Y, W, H);
			UImage* LoseCoin = MakeImage(CatUi::Texture(TEXT("UI"), TEXT("ResultCoin")), X, Y, W, H);
			ResultWidgets.Add(LoseCoin);
			LoseWidgets.Add(LoseCoin);
			Screen(Rect(TEXT("ResultLoseCoinText")), X, Y, W, H);
			LoseCoinText = MakeText(X, Y, W, H, 54, Pink);
			ResultWidgets.Add(LoseCoinText);
			LoseWidgets.Add(LoseCoinText);
		}

		const auto ArtButton = [&](const TCHAR* Id, const TCHAR* Texture, TFunction<void()> OnClick) -> UButton*
		{
			Screen(Rect(Id), X, Y, W, H);
			UButton* Button = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			Button->SetStyle(CatUi::ImageButton(CatUi::Texture(TEXT("UI"), Texture)));
			Place(Button, X, Y, W, H);
			BindClick(Button, MoveTemp(OnClick));
			ResultWidgets.Add(Button);
			return Button;
		};
		ContinueButton = ArtButton(TEXT("ResultNext"), TEXT("ResultNext"), [this]() { GetGameInstance()->GetSubsystem<UMetaSubsystem>()->AfterResult(); });
		WinWidgets.Add(ContinueButton);
		RetryButton = ArtButton(TEXT("ResultRetry"), TEXT("SettingsRestart"), [this]() { RestartLevel(); });
		LoseWidgets.Add(RetryButton);
		HomeButton = ArtButton(TEXT("ResultHome"), TEXT("SettingsHome"), [this]() { GetGameInstance()->GetSubsystem<UMetaSubsystem>()->LeaveBattle(); });
		LoseWidgets.Add(HomeButton);
	}

	// b4 的进关提示：看完才开始。按钮借标题页的开始按钮
	{
		const FUiRect R = Rect(TEXT("BattleGuideOk"));
		GuideButton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		GuideButton->SetStyle(CatUi::ImageButton(CatUi::Texture(TEXT("UI"), TEXT("TitleStart"))));
		PlaceAt(GuideButton, R);
		BindClick(GuideButton, [this]() { SendCommand(EBattleCommand::ReleaseGuide); });
	}

	{
		const FUiRect R = Rect(TEXT("BattleToast"));
		ToastPanel = MakeImage(Paper, R.Pos.X, R.Pos.Y, R.Size.X, R.Size.Y);
		ToastText = MakeText(R.Pos.X + 60.0, R.Pos.Y + 34.0, R.Size.X - 120.0, R.Size.Y - 60.0, 18, CatUi::Ink);
		ToastText->SetJustification(ETextJustify::Center);
		ToastPanel->SetVisibility(ESlateVisibility::Collapsed);
		ToastText->SetVisibility(ESlateVisibility::Collapsed);
	}

	bBuilt = true;
}

void UBattleWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ABattleView* View = GetView();
	if (!View || !GetSubsystem() || !GetSubsystem()->GetBattle() || View->GetArt().Layers.Num() == 0)
	{
		return;
	}
	if (!bBuilt)
	{
		Build();
	}
	Refresh();

	// 规则拒绝的操作弹提示；提示条最后 0.4 秒淡出
	if (UBattleSubsystem* Subsystem = GetSubsystem())
	{
		const FString Rejection = Subsystem->TakeRejection();
		if (!Rejection.IsEmpty())
		{
			ShowToast(Rejection);
		}
	}
	ToastLeft = FMath::Max(0.f, ToastLeft - InDeltaTime);
	const ESlateVisibility ToastVisibility = ToastLeft > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	ToastPanel->SetVisibility(ToastVisibility);
	ToastText->SetVisibility(ToastVisibility);
	const float ToastAlpha = FMath::Clamp(ToastLeft / 0.4f, 0.f, 1.f);
	ToastPanel->SetRenderOpacity(ToastAlpha);
	ToastText->SetRenderOpacity(ToastAlpha);
}

void UBattleWidget::Refresh()
{
	UBattleSubsystem* Subsystem = GetSubsystem();
	FBattle* Battle = Subsystem->GetBattle();
	ABattleView* View = GetView();
	UMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaSubsystem>();
	const bool bInBattle = Meta->GetScreen() == ECatScreen::Battle;
	Root->SetVisibility(bInBattle ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	if (!bInBattle)
	{
		return;
	}
	Meta->SettleBattle();
	const FBattleState& State = Battle->GetState();
	const FLevelConfig& Level = Battle->GetLevel();
	const FRulesConfig& Rules = Battle->GetRules();
	const bool bOngoing = State.Result == EBattleResult::Ongoing;

	// 血量都画在头顶和城堡上，这里只写要花的东西
	// 左上只有图标和数字（要求不要文字）
	InfoText->SetText(FText::AsNumber(State.Fish));
	CardText->SetText(FText::AsNumber(State.CardUses));
	CardIcon->SetVisibility(Level.bHasCard ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	CardText->SetVisibility(Level.bHasCard ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	FString UnitInfo;
	if (const FUnit* Unit = View->GetSelect() == EBattleSelect::Unit ? Battle->FindUnit(View->GetSelectedUnit()) : nullptr)
	{
		// 右下信息页左边只有窄窄一列，一行一项
		const FString Name = Unit->Element == EElement::Hero ? FString(TEXT("主角")) : FString::Printf(TEXT("%s%s猫"), Unit->bElite ? TEXT("精英") : TEXT(""), ElementName(Unit->Element));
		UnitInfo = FString::Printf(TEXT("%s\nLv%d\n血%d/%d\n攻%d\n移%d\n速%d"), *Name, Unit->Level, Unit->Hp, Unit->MaxHp, Unit->Atk, Unit->Move, Unit->Speed);
	}
	UnitText->SetText(FText::FromString(UnitInfo));

	const bool bHasBelt = Level.PlayerBeltInterval > 0 || State.PlayerBelt.Num() > 0;
	BeltStrip->SetVisibility(bHasBelt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	for (int32 ItemSlot = 0; ItemSlot < BeltButtons.Num(); ++ItemSlot)
	{
		const bool bFilled = State.PlayerBelt.IsValidIndex(ItemSlot);
		BeltButtons[ItemSlot]->SetVisibility(bHasBelt ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		BeltButtons[ItemSlot]->SetIsEnabled(bOngoing);
		const bool bSelected = View->GetSelect() == EBattleSelect::Belt && View->GetSelectedSlot() == ItemSlot;
		BeltGlows[ItemSlot]->SetVisibility(bHasBelt && bSelected ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		UImage* Portrait = BeltImages[ItemSlot];
		if (bFilled)
		{
			const FUnit& Unit = State.PlayerBelt[ItemSlot];
			const FString Art = Unit.Element == EElement::Hero ? FString(TEXT("Hero")) : FString::Printf(TEXT("Cat_%s_%d"), Unit.Element == EElement::Fire ? TEXT("fire") : (Unit.Element == EElement::Wind ? TEXT("wind") : TEXT("water")), FMath::Clamp(Unit.Level, 1, 3));
			Portrait->SetBrushFromTexture(CatUi::Texture(TEXT("Units"), Art));
			Portrait->SetVisibility(bHasBelt ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
		else
		{
			Portrait->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	for (auto& Pair : CardButtons)
	{
		const bool bInHand = Battle->GetSetup().Hand.Contains((ECard)Pair.Key);
		const bool bUsable = Level.bHasCard && bInHand && State.CardUses > 0;
		Pair.Value->SetIsEnabled(bOngoing);
		Pair.Value->SetRenderOpacity(bUsable ? 1.f : 0.45f);
		if ((ECard)Pair.Key == ECard::Swap)
		{
			// 交换卡没有美术图，手上没有就不显示
			Pair.Value->SetVisibility(Level.bHasCard && bInHand ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
	}
	UndoButton->SetIsEnabled(bOngoing);
	// 配置表：有魔法石时相关按钮闪烁，提醒可以用。b3 没有传送带，但魔法石换来的猫也要能部署。
	const float Flash = 0.65f + 0.35f * FMath::Sin((float)GetWorld()->GetTimeSeconds() * 5.f);
	const bool bShowRedeem = bHasBelt || State.Fish > 0;
	for (UButton* Button : RedeemButtons)
	{
		const bool bCan = bOngoing && State.Fish >= Rules.CatCost;
		Button->SetIsEnabled(bOngoing);
		Button->SetVisibility(bShowRedeem ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		Button->SetRenderOpacity(bCan ? Flash : 0.55f);
	}
	const bool bCanUpgrade = bOngoing && Level.bHasPlayerBase && State.Fish >= Rules.UpgradeCost;
	UpgradeButton->SetIsEnabled(bOngoing && Level.bHasPlayerBase);
	UpgradeButton->SetVisibility(Level.bHasPlayerBase ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	UpgradeButton->SetRenderOpacity(bCanUpgrade ? Flash : 0.55f);
	GuideButton->SetVisibility(State.bEnemyPaused && Level.GuideAction == EGuideAction::Manual ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);

	FString Hint;
	if (State.bEnemyPaused)
	{
		switch (Level.GuideAction)
		{
		// 第 1、3 关文案照 2026-11-19 试玩反馈
		case EGuideAction::Attack: Hint = TEXT("行动条满后，猫猫头上出现叹号，可以行动\n先点击猫猫脚下的格子，再点击敌方大本营"); break;
		case EGuideAction::Move: Hint = TEXT("点猫，再点绿格走位"); break;
		case EGuideAction::Merge: Hint = TEXT("点击猫猫，再点同类猫猫，让两只Lv.1猫碰撞合成一只更强大的Lv.2猫猫"); break;
		case EGuideAction::Deploy: Hint = TEXT("点传送带上的猫，再点绿格部署"); break;
		case EGuideAction::Card: Hint = TEXT("点书签上的地形卡，再点金格"); break;
		case EGuideAction::Manual: Hint = Level.Tip; break;
		default: break;
		}
	}
	else if (View->GetSelect() == EBattleSelect::Card)
	{
		Hint = View->GetSelectedCard() == ECard::Swap ? TEXT("点两个格子交换") : TEXT("点金格放地形");
	}
	else if (View->IsBaseGuideOn())
	{
		// 第 2 关走完第一步后接着引导去打大本营，能打到的格子同时标红，打中一下就收起
		Hint = FString::Printf(TEXT("继续移动其他猫猫，并攻击敌方大本营吧\n在临近大本营的%d格可以攻击敌方大本营"), Battle->GetBaseAttackCells(ESide::Enemy).Num());
	}
	else if (State.bAutoAttack)
	{
		Hint = TEXT("自动攻击模式");
	}
#if !UE_BUILD_SHIPPING
	if (FParse::Param(FCommandLine::Get(), TEXT("CatClean")))
	{
		Hint.Reset(); // 截宣传片画面时不要操作提示
	}
#endif
	HintText->SetText(FText::FromString(Hint));
	HintText->SetVisibility(bOngoing ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	if (GmState && bGmOpen)
	{
		GmState->SetText(FText::FromString(FString::Printf(TEXT("攻击：%s\n满条暂停：%s\n种子：%d"), State.bAutoAttack ? TEXT("自动") : TEXT("手动"), State.bPauseOnPlayerFull ? TEXT("开") : TEXT("关"), Battle->GetSetup().Seed)));
	}

	const bool bShowResult = !bOngoing;
	for (UWidget* Widget : ResultWidgets)
	{
		const bool bPassive = Widget->IsA<UTextBlock>() || Widget->IsA<UImage>();
		Widget->SetVisibility(bShowResult ? (bPassive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Visible) : ESlateVisibility::Collapsed);
	}
	if (bShowResult)
	{
		const bool bWin = State.Result == EBattleResult::Win;
		for (UWidget* Widget : WinWidgets)
		{
			if (!bWin)
			{
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		for (UWidget* Widget : LoseWidgets)
		{
			if (bWin)
			{
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		if (bWin)
		{
			const FBattleReward& Reward = Meta->GetLastReward();
			UTexture2D* Full = CatUi::Texture(TEXT("UI"), TEXT("ResultStar"));
			UTexture2D* Empty = CatUi::Texture(TEXT("UI"), TEXT("ResultStarEmpty"));
			for (int32 Index = 0; Index < StarImages.Num(); ++Index)
			{
				StarImages[Index]->SetBrushFromTexture(Index < State.Stars ? Full : Empty);
			}
			ResultText->SetText(FText::FromString(FString::Printf(TEXT("%d×%.1f=%d"), Reward.Base, Reward.Mult, Reward.BaseGold)));
			StoneText->SetText(FText::FromString(Reward.First > 0 ? FString::Printf(TEXT("+%d (1st:+%d)"), Reward.Fish, Reward.First) : FString::Printf(TEXT("+%d"), Reward.Fish)));
			CoinText->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Reward.Total)));
		}
		else
		{
			LoseCoinText->SetText(FText::FromString(FString::Printf(TEXT("+%d"), Meta->GetLastLoseShards())));
		}
	}
}
