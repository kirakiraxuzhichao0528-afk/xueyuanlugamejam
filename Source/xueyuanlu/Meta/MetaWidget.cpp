#include "Meta/MetaWidget.h"

#include "Battle/BattleSubsystem.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "HAL/FileManager.h"
#include "TextureCompiler.h"
#include "Misc/Paths.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "Engine/GameInstance.h"
#include "Meta/MetaSubsystem.h"
#include "MediaTexture.h"
#include "View/CatUiStyle.h"
#include "Rendering/DrawElements.h"
#include "View/BattleWidget.h"

namespace
{
	// 界面按 1600×900 的虚拟坐标摆，再换算成比例，窗口大小变了也不乱。
	const double VirtualW = 1600.0;
	const double VirtualH = 900.0;

	const FLinearColor Paper = FLinearColor::FromSRGBColor(FColor(0xF4, 0xF0, 0xE4));
	const FLinearColor Ink = FLinearColor::FromSRGBColor(FColor(0x2C, 0x2C, 0x2A));
	const FLinearColor Muted = FLinearColor::FromSRGBColor(FColor(0x8A, 0x85, 0x77));
	const FLinearColor Button = FLinearColor::FromSRGBColor(FColor(0xFF, 0xFF, 0xFF));
	const FLinearColor Accent = FLinearColor::FromSRGBColor(FColor(0xEF, 0x9F, 0x27));
	const FLinearColor Locked = FLinearColor::FromSRGBColor(FColor(0xD6, 0xD2, 0xC6));

	FSlateBrush BoxBrush(const FLinearColor& Color)
	{
		FSlateBrush Brush;
		Brush.DrawAs = ESlateBrushDrawType::Box;
		Brush.TintColor = Color;
		return Brush;
	}

	FButtonStyle BoxStyle(const FLinearColor& Color)
	{
		FButtonStyle Style;
		Style.SetNormal(BoxBrush(Color));
		Style.SetHovered(BoxBrush(Color * FLinearColor(0.9f, 0.9f, 0.9f, 1.f)));
		Style.SetPressed(BoxBrush(Color * FLinearColor(0.75f, 0.75f, 0.75f, 1.f)));
		Style.SetDisabled(BoxBrush(Color * FLinearColor(0.8f, 0.8f, 0.8f, 0.6f)));
		return Style;
	}

	const TCHAR* CardName(ECard Card)
	{
		switch (Card)
		{
		case ECard::Water: return TEXT("生成水域");
		case ECard::High: return TEXT("生成高地");
		case ECard::Lava: return TEXT("生成火焰地");
		case ECard::Grass: return TEXT("生成草丛");
		case ECard::Rift: return TEXT("生成裂谷");
		case ECard::Swap: return TEXT("交换地块");
		default: return TEXT("?");
		}
	}
}

UMetaSubsystem* UMetaWidget::GetMeta() const
{
	UGameInstance* Instance = GetGameInstance();
	return Instance ? Instance->GetSubsystem<UMetaSubsystem>() : nullptr;
}

TSharedRef<SWidget> UMetaWidget::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
		WidgetTree->RootWidget = Root;
		SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	}
	return Super::RebuildWidget();
}

void UMetaWidget::NativeConstruct()
{
	Super::NativeConstruct();
	if (UMetaSubsystem* Meta = GetMeta())
	{
		ScreenHandle = Meta->OnScreenChanged.AddUObject(this, &UMetaWidget::Rebuild);
	}
	Rebuild();
}

void UMetaWidget::NativeDestruct()
{
	if (UMetaSubsystem* Meta = GetMeta())
	{
		Meta->OnScreenChanged.Remove(ScreenHandle);
	}
	Super::NativeDestruct();
}

int32 UMetaWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& CullingRect, FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& WidgetStyle, bool bParentEnabled) const
{
	int32 Layer = Super::NativePaint(Args, Geometry, CullingRect, OutDrawElements, LayerId, WidgetStyle, bParentEnabled);
	const FVector2D Size = Geometry.GetLocalSize();
	const FVector2D Scale(Size.X / VirtualW, Size.Y / VirtualH);
	++Layer;
	for (const FMetaLine& Line : Lines)
	{
		TArray<FVector2D> Points;
		Points.Add(Line.A * Scale);
		Points.Add(Line.B * Scale);
		FSlateDrawElement::MakeLines(OutDrawElements, Layer, Geometry.ToPaintGeometry(), Points, ESlateDrawEffect::None, Line.Color, true, Line.Thickness);
	}
	return Layer;
}

static void PlaceVirtual(UCanvasPanelSlot* Slot, double X, double Y, double W, double H)
{
	Slot->SetAnchors(FAnchors(X / VirtualW, Y / VirtualH, (X + W) / VirtualW, (Y + H) / VirtualH));
	Slot->SetOffsets(FMargin(0.f));
}

void UMetaWidget::AddBackground(const FLinearColor& Color)
{
	AddBox(0.0, 0.0, VirtualW, VirtualH, Color);
}

void UMetaWidget::AddBox(double X, double Y, double W, double H, const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Image->SetBrush(BoxBrush(Color));
	PlaceVirtual(Root->AddChildToCanvas(Image), X, Y, W, H);
}

UTextBlock* UMetaWidget::AddText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetFont(CatUi::Font(Size));
	Block->SetColorAndOpacity(FSlateColor(Color));
	Block->SetAutoWrapText(true);
	Block->SetText(FText::FromString(Text));
	if (bCenter)
	{
		Block->SetJustification(ETextJustify::Center);
	}
	Block->SetVisibility(ESlateVisibility::HitTestInvisible);
	PlaceVirtual(Root->AddChildToCanvas(Block), X, Y, W, H);
	return Block;
}

UButton* UMetaWidget::AddButton(double X, double Y, double W, double H, const FString& Label, const FLinearColor& Color, TFunction<void()> OnClick, bool bEnabled, int32 FontSize)
{
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	// 统一用撕边纸条做按钮底；Color 只在 GM（开发版）里区分用
	Btn->SetStyle(Color == Locked ? BoxStyle(Color) : CatUi::PaperButton());
	Btn->SetIsEnabled(bEnabled);
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Text->SetFont(CatUi::Font(FontSize));
	Text->SetColorAndOpacity(FSlateColor(bEnabled ? CatUi::Ink : CatUi::Muted));
	Text->SetJustification(ETextJustify::Center);
	Text->SetText(FText::FromString(Label));
	Btn->AddChild(Text);
	PlaceVirtual(Root->AddChildToCanvas(Btn), X, Y, W, H);

	UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
	Handler->Handler = MoveTemp(OnClick);
	ClickHandlers.Add(Handler);
	Btn->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
	FxHandlers.Add(CatUi::AddFx(Btn, this));
	return Btn;
}

void UMetaWidget::AddHeader(const FString& Title)
{
	UMetaSubsystem* Meta = GetMeta();
	AddButton(30.0, 24.0, 110.0, 44.0, TEXT("返回"), Button, [Meta]() { Meta->ShowScreen(ECatScreen::Home); });
	AddText(170.0, 28.0, 700.0, 44.0, Title, 18, Ink);
	AddArtImage(TEXT("IconShard"), FVector2D(1200.0 / VirtualW, 26.0 / VirtualH), FVector2D(44.0 / VirtualW, 44.0 / VirtualH));
	AddText(1250.0, 30.0, 320.0, 40.0, FString::Printf(TEXT("元素碎片 %d"), Meta->GetGame().Save.Coins), 15, Ink);
}

void UMetaWidget::Rebuild()
{
	UMetaSubsystem* Meta = GetMeta();
	if (!Root || !Meta)
	{
		return;
	}
	Root->ClearChildren();
	TitleLogo = nullptr;
	MapPointers.Reset();
	ClickHandlers.Reset();
	FloatHandlers.Reset();
	FxHandlers.Reset();
	Lines.Reset();
	if (Ui.Num() == 0)
	{
		LoadUiLayout(Ui);
	}

	switch (Meta->GetScreen())
	{
	case ECatScreen::Title: BuildTitle(); break;
	case ECatScreen::Movie: BuildMovie(); break;
	case ECatScreen::Story: BuildStory(); break;
	case ECatScreen::Home: BuildHome(); break;
	case ECatScreen::Map: BuildMap(); break;
	case ECatScreen::Tree: BuildTree(); break;
	case ECatScreen::Codex: BuildCodex(); break;
	case ECatScreen::Book: BuildBook(); break;
	case ECatScreen::Deck: BuildDeck(); break;
	case ECatScreen::Gm: BuildGm(); break;
	default: break;
	}
	if (Meta->IsSettingsOpen())
	{
		BuildSettings();
	}
	BuildToast();
}

void UMetaWidget::BuildTitle()
{
	UMetaSubsystem* Meta = GetMeta();
	AddBackground(FLinearColor::Black);
	const auto Rect = [this](const TCHAR* Id) { const FUiRect* Found = Ui.Find(Id); return Found ? *Found : FUiRect(); };
	const FUiRect Bg = Rect(TEXT("TitleBg"));
	AddArtImage(TEXT("TitleBg"), Bg.Pos, Bg.Size);
	const FUiRect Logo = Rect(TEXT("TitleLogo"));
	TitleLogo = AddArtImage(TEXT("TitleLogo"), Logo.Pos, Logo.Size);
	TitleAge = 0.f;
	const FUiRect Start = Rect(TEXT("TitleStart"));
	AddArtButton(TEXT("TitleStart"), Start.Pos, Start.Size, [Meta]() { Meta->StartFromTitle(); }, true);
}

void UMetaWidget::BuildMovie()
{
	// 开局动画：黑底全屏放视频，点哪里都跳过
	UMetaSubsystem* Meta = GetMeta();
	AddBackground(FLinearColor::Black);
	UImage* Video = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	FSlateBrush Brush;
	Brush.SetResourceObject(Meta->GetMovieTexture());
	Brush.ImageSize = FVector2D(1920.0, 1080.0);
	Video->SetBrush(Brush);
	Video->SetVisibility(ESlateVisibility::HitTestInvisible);
	PlaceVirtual(Root->AddChildToCanvas(Video), 0.0, 0.0, VirtualW, VirtualH);
	UButton* Skip = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Skip->SetStyle(CatUi::EmptyButton());
	PlaceVirtual(Root->AddChildToCanvas(Skip), 0.0, 0.0, VirtualW, VirtualH);
	UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
	Handler->Handler = [Meta]() { Meta->FinishMovie(); };
	ClickHandlers.Add(Handler);
	Skip->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
}

void UMetaWidget::NativeTick(const FGeometry& Geometry, float DeltaSeconds)
{
	Super::NativeTick(Geometry, DeltaSeconds);
	ToastLeft = FMath::Max(0.f, ToastLeft - DeltaSeconds);
	if (ToastPanel && ToastText)
	{
		const ESlateVisibility ToastVisibility = ToastLeft > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
		const float Alpha = FMath::Clamp(ToastLeft / 0.4f, 0.f, 1.f);
		ToastPanel->SetVisibility(ToastVisibility);
		ToastText->SetVisibility(ToastVisibility);
		ToastPanel->SetRenderOpacity(Alpha);
		ToastText->SetRenderOpacity(Alpha);
	}
	MapAge += DeltaSeconds;
	for (UImage* Pointer : MapPointers)
	{
		if (Pointer)
		{
			Pointer->SetRenderTranslation(FVector2D(0.0, FMath::Sin(MapAge * 4.f) * Geometry.GetLocalSize().Y * 0.008f));
		}
	}
	if (TitleLogo)
	{
		// 标题字慢慢上下浮，幅度按屏幕高的 0.6%
		TitleAge += DeltaSeconds;
		const float Height = Geometry.GetLocalSize().Y;
		TitleLogo->SetRenderTranslation(FVector2D(0.0, FMath::Sin(TitleAge * 1.6f) * Height * 0.006f));
	}
}

FSlateFontInfo UMetaWidget::StoryFont(int32 Size)
{
	return CatUi::Font(Size);
}

UImage* UMetaWidget::AddTextureImage(UTexture2D* Texture, double X, double Y, double W, double H)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (Texture)
	{
		Image->SetBrushFromTexture(Texture);
	}
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	PlaceVirtual(Root->AddChildToCanvas(Image), X, Y, W, H);
	return Image;
}

UTextBlock* UMetaWidget::AddShadowText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter)
{
	UTextBlock* Block = AddStoryText(X, Y, W, H, Text, Size, Color, bCenter);
	Block->SetShadowOffset(FVector2D(1.5, 1.5));
	Block->SetShadowColorAndOpacity(FLinearColor(0.05f, 0.04f, 0.03f, 0.85f));
	return Block;
}

void UMetaWidget::ShowToast(const FString& Message)
{
	ToastMessage = Message;
	ToastLeft = CatUi::ToastSeconds;
	if (ToastText)
	{
		ToastText->SetText(FText::FromString(Message));
	}
}

void UMetaWidget::BuildToast()
{
	// 每次重建界面都放在最上层；上一条没播完的接着播
	ToastPanel = AddTextureImage(CatUi::Texture(TEXT("UI"), TEXT("StoryCaption")), 420.0, 760.0, 760.0, 96.0);
	ToastText = AddStoryText(450.0, 788.0, 700.0, 40.0, ToastMessage, 18, CatUi::Ink, true);
	const ESlateVisibility ToastVisibility = ToastLeft > 0.f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	ToastPanel->SetVisibility(ToastVisibility);
	ToastText->SetVisibility(ToastVisibility);
}

void UMetaWidget::AddCoinBadge(double X, double Y)
{
	AddTextureImage(CatUi::Texture(TEXT("UI"), TEXT("IconShard")), X, Y, 40.0, 40.0);
	AddShadowText(X + 48.0, Y + 4.0, 260.0, 36.0, FString::Printf(TEXT("元素碎片 %d"), GetMeta()->GetGame().Save.Coins), 17, CatUi::PaperText);
}

UTextBlock* UMetaWidget::AddStoryText(double X, double Y, double W, double H, const FString& Text, int32 Size, const FLinearColor& Color, bool bCenter)
{
	UTextBlock* Block = AddText(X, Y, W, H, Text, Size, Color, bCenter);
	Block->SetFont(StoryFont(Size));
	Block->SetLineHeightPercentage(1.15f);
	return Block;
}

void UMetaWidget::BuildStory()
{
	// 绘本样式：纸底，上面是剧情图，下面一条撕边纸写字；点哪里都翻下一张
	UMetaSubsystem* Meta = GetMeta();
	const FStoryEntry& Story = Meta->GetStory();
	const FLinearColor StoryInk = FLinearColor::FromSRGBColor(FColor(0x3A, 0x2E, 0x28));
	const FLinearColor StoryAccent = FLinearColor::FromSRGBColor(FColor(0xB5, 0x56, 0x2E));
	const FLinearColor StoryMuted = FLinearColor::FromSRGBColor(FColor(0x8C, 0x7B, 0x68));
	AddArtImage(TEXT("StoryPaper"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));

	const int32 Page = FMath::Clamp(Meta->GetStoryPage(), 0, FMath::Max(0, Story.Images.Num() - 1));
	UTexture2D* Picture = nullptr;
	if (Story.Images.IsValidIndex(Page))
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/Story/T_%s.T_%s"), *Story.Images[Page], *Story.Images[Page]);
		Picture = LoadObject<UTexture2D>(nullptr, *Path);
#if WITH_EDITOR
		// 编辑器里贴图后台编译，没编完时尺寸是占位图的，竖版漫画页会被拉成方的
		if (Picture)
		{
			UTexture* const Pending[] = { Picture };
			FTextureCompilingManager::Get().FinishCompilation(Pending);
		}
#endif
	}

	const FString Hint = Story.Images.Num() > 1 ? FString::Printf(TEXT("%d / %d　点击继续  >"), Page + 1, Story.Images.Num()) : FString(TEXT("点击继续  >"));
	if (Picture)
	{
		// 图放在上方的框里，按比例缩到框内；竖版漫画页也一样，两边露出纸底
		const double BoxTop = 26.0, BoxHeight = 626.0, BoxWidth = 1500.0;
		const double Aspect = (double)Picture->GetSizeX() / FMath::Max(1, Picture->GetSizeY());
		double H = BoxHeight, W = H * Aspect;
		if (W > BoxWidth)
		{
			W = BoxWidth;
			H = W / Aspect;
		}
		const double X = (VirtualW - W) * 0.5, Y = BoxTop + (BoxHeight - H) * 0.5;
		AddBox(X + 7.0, Y + 9.0, W, H, FLinearColor(0.15f, 0.1f, 0.06f, 0.22f));
		UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Image->SetBrushFromTexture(Picture);
		Image->SetVisibility(ESlateVisibility::HitTestInvisible);
		PlaceVirtual(Root->AddChildToCanvas(Image), X, Y, W, H);

		const double StripX = 100.0, StripY = 640.0, StripW = 1400.0, StripH = 247.0;
		AddArtImage(TEXT("StoryCaption"), FVector2D(StripX / VirtualW, StripY / VirtualH), FVector2D(StripW / VirtualW, StripH / VirtualH));
		AddStoryText(StripX + 80.0, StripY + 34.0, 900.0, 44.0, Story.Title, 22, StoryAccent);
		AddStoryText(StripX + 80.0, StripY + 82.0, StripW - 160.0, 110.0, Story.Text, 19, StoryInk);
		AddStoryText(StripX + StripW - 420.0, StripY + 188.0, 340.0, 30.0, Hint, 13, StoryMuted)->SetJustification(ETextJustify::Right);
	}
	else
	{
		// 没有图的剧情和奖励提示：一张大纸条居中
		const double CardX = 170.0, CardY = 170.0, CardW = 1260.0, CardH = 520.0;
		AddArtImage(TEXT("StoryCaption"), FVector2D(CardX / VirtualW, CardY / VirtualH), FVector2D(CardW / VirtualW, CardH / VirtualH));
		AddStoryText(CardX + 90.0, CardY + 70.0, CardW - 180.0, 50.0, Story.Title, 24, StoryAccent, true);
		AddStoryText(CardX + 90.0, CardY + 140.0, CardW - 180.0, 300.0, Story.Text, 18, StoryInk, true);
		AddStoryText(CardX + 90.0, CardY + CardH - 80.0, CardW - 180.0, 30.0, Hint, 13, StoryMuted, true);
	}

	// 整屏透明按钮，点哪里都继续
	FSlateBrush Empty;
	Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
	FButtonStyle Style;
	Style.SetNormal(Empty);
	Style.SetHovered(Empty);
	Style.SetPressed(Empty);
	Style.SetDisabled(Empty);
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Btn->SetStyle(Style);
	PlaceVirtual(Root->AddChildToCanvas(Btn), 0.0, 0.0, VirtualW, VirtualH);
	UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
	Handler->Handler = [Meta]() { Meta->StoryContinue(); };
	ClickHandlers.Add(Handler);
	Btn->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
}

UImage* UMetaWidget::AddArtImage(FName Id, const FVector2D& Pos, const FVector2D& Size)
{
	const FString Path = FString::Printf(TEXT("/Game/Art/UI/T_%s.T_%s"), *Id.ToString(), *Id.ToString());
	UImage* Image = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	Image->SetBrushFromTexture(LoadObject<UTexture2D>(nullptr, *Path));
	Image->SetVisibility(ESlateVisibility::HitTestInvisible);
	PlaceVirtual(Root->AddChildToCanvas(Image), Pos.X * VirtualW, Pos.Y * VirtualH, Size.X * VirtualW, Size.Y * VirtualH);
	return Image;
}

UButton* UMetaWidget::AddArtButton(FName Id, const FVector2D& Pos, const FVector2D& Size, TFunction<void()> OnClick, bool bEnabled)
{
	const FString Path = FString::Printf(TEXT("/Game/Art/UI/T_%s.T_%s"), *Id.ToString(), *Id.ToString());
	FSlateBrush Brush;
	Brush.SetResourceObject(LoadObject<UTexture2D>(nullptr, *Path));
	FButtonStyle Style;
	Brush.TintColor = FLinearColor::White;
	Style.SetNormal(Brush);
	Brush.TintColor = FLinearColor(1.2f, 1.15f, 1.0f, 1.f);
	Style.SetHovered(Brush);
	Brush.TintColor = FLinearColor(0.8f, 0.8f, 0.8f, 1.f);
	Style.SetPressed(Brush);
	Brush.TintColor = FLinearColor(0.45f, 0.45f, 0.45f, 1.f);
	Style.SetDisabled(Brush);
	UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	Btn->SetStyle(Style);
	Btn->SetIsEnabled(bEnabled);
	PlaceVirtual(Root->AddChildToCanvas(Btn), Pos.X * VirtualW, Pos.Y * VirtualH, Size.X * VirtualW, Size.Y * VirtualH);
	UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
	Handler->Handler = MoveTemp(OnClick);
	ClickHandlers.Add(Handler);
	Btn->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
	FxHandlers.Add(CatUi::AddFx(Btn, this));
	return Btn;
}

void UMetaWidget::BuildHome()
{
	UMetaSubsystem* Meta = GetMeta();
	FMetaGame& Game = Meta->GetGame();
	AddBackground(Paper);
	const auto Rect = [this](const TCHAR* Id) { const FUiRect* Found = Ui.Find(Id); return Found ? *Found : FUiRect(); };
	const FUiRect Bg = Rect(TEXT("HomeBg"));
	AddArtImage(TEXT("HomeBg"), Bg.Pos, Bg.Size);

	// 远征：地图没开时接着打前三关
	const FUiRect MapRect = Rect(TEXT("HomeMap"));
	AddArtButton(TEXT("HomeMap"), MapRect.Pos, MapRect.Size, [Meta]()
	{
		FMetaGame& Inner = Meta->GetGame();
		const FName Next = Inner.NextLinearLevel();
		if (!Next.IsNone())
		{
			Meta->ClickNode(Inner.FindNodeForLevel(Next)->Id);
		}
		else
		{
			Meta->ShowScreen(ECatScreen::Map);
		}
	}, true);
	const bool bTree = Game.Save.bTreeUnlocked;
	const FUiRect TreeRect = Rect(TEXT("HomeTree"));
	const auto NotOpen = [this]() { ShowToast(TEXT("走过第 4 关后的宝箱或事件，就能打开")); };
	UButton* TreeButton = AddArtButton(TEXT("HomeTree"), TreeRect.Pos, TreeRect.Size, [Meta, bTree, NotOpen]() { if (bTree) { Meta->ShowScreen(ECatScreen::Tree); } else { NotOpen(); } }, true);
	TreeButton->SetRenderOpacity(bTree ? 1.f : 0.55f);
	const FUiRect CodexRect = Rect(TEXT("HomeCodex"));
	UButton* CodexButton = AddArtButton(TEXT("HomeCodex"), CodexRect.Pos, CodexRect.Size, [Meta, bTree, NotOpen]() { if (bTree) { Meta->ShowScreen(ECatScreen::Codex); } else { NotOpen(); } }, true);
	CodexButton->SetRenderOpacity(bTree ? 1.f : 0.55f);
	const FUiRect SettingsRect = Rect(TEXT("HomeSettings"));
	AddArtButton(TEXT("HomeSettings"), SettingsRect.Pos, SettingsRect.Size, [Meta]() { Meta->OpenSettings(false); }, true);
	const FUiRect BookRect = Rect(TEXT("HomeBook"));
	// 书：剧情回顾（2026-11-19 试玩反馈：收录所有剧情，不只序章）
	AddArtButton(TEXT("HomeBook"), BookRect.Pos, BookRect.Size, [Meta]() { Meta->ShowScreen(ECatScreen::Book); }, true);
	const FUiRect CoinRect = Rect(TEXT("HomeCoins"));
	AddArtImage(TEXT("HomeCoins"), CoinRect.Pos, CoinRect.Size);
	// 碎片数：大字写在纸上硬币右边，墨色带浅色描边（2026-11-19 试玩反馈：数字放得好看一点）
	UTextBlock* Coins = AddText((CoinRect.Pos.X + CoinRect.Size.X * 0.47) * VirtualW, (CoinRect.Pos.Y + CoinRect.Size.Y * 0.25) * VirtualH, CoinRect.Size.X * 0.45 * VirtualW, CoinRect.Size.Y * 0.24 * VirtualH, FString::FromInt(Game.Save.Coins), 60, FLinearColor::FromSRGBColor(FColor(0x4A, 0x32, 0x22)));
	Coins->SetRenderTransformAngle(-4.f); // 纸片本身有点歪，字跟着歪一点
	FSlateFontInfo CoinFont = Coins->GetFont();
	CoinFont.OutlineSettings.OutlineSize = 2;
	CoinFont.OutlineSettings.OutlineColor = FLinearColor(0.98f, 0.95f, 0.86f, 0.9f);
	Coins->SetFont(CoinFont);
	Coins->SetAutoWrapText(false);
#if !UE_BUILD_SHIPPING
	// 开发版截宣传片画面时带 -CatClean，不显示 GM
	if (!FParse::Param(FCommandLine::Get(), TEXT("CatClean")))
	{
		// GM 只在开发版里有，正式包隐藏
		AddButton(1500.0, 850.0, 80.0, 36.0, TEXT("GM"), Locked, [Meta]() { Meta->ShowScreen(ECatScreen::Gm); });
	}
#endif
}

void UMetaWidget::BuildSettings()
{
	UMetaSubsystem* Meta = GetMeta();
	const bool bInBattle = Meta->IsSettingsInBattle();
	AddBox(0.0, 0.0, VirtualW, VirtualH, FLinearColor(0.f, 0.f, 0.f, 0.55f));
	const auto Rect = [this](const TCHAR* Id) { const FUiRect* Found = Ui.Find(Id); return Found ? *Found : FUiRect(); };
	const FUiRect Bg = Rect(TEXT("SettingsBg"));
	AddArtImage(TEXT("SettingsBg"), Bg.Pos, Bg.Size);
	const FUiRect Close = Rect(TEXT("SettingsClose"));
	AddArtButton(TEXT("SettingsClose"), Close.Pos, Close.Size, [Meta]() { Meta->CloseSettings(); }, true);
	if (bInBattle)
	{
		const FUiRect Restart = Rect(TEXT("SettingsRestart"));
		AddArtButton(TEXT("SettingsRestart"), Restart.Pos, Restart.Size, [Meta]() { Meta->CloseSettings(); Meta->RetryBattle(); }, true);
		const FUiRect Home = Rect(TEXT("SettingsHome"));
		AddArtButton(TEXT("SettingsHome"), Home.Pos, Home.Size, [Meta]() { Meta->CloseSettings(); Meta->LeaveBattle(); }, true);
	}
	else
	{
		// 主页的设置：重置存档（现场展示换人玩）。借「重开」那张图摆在同一个位置，灰条上写字；点两次才删
		const FUiRect Reset = Rect(TEXT("SettingsRestart"));
		AddArtButton(TEXT("SettingsRestart"), Reset.Pos, Reset.Size, [this, Meta]()
		{
			const float Now = (float)FPlatformTime::Seconds();
			if (Now < ResetArmedUntil)
			{
				ResetArmedUntil = -1.f;
				Meta->ResetSave();
				return;
			}
			ResetArmedUntil = Now + CatUi::ToastSeconds;
			ShowToast(TEXT("再点一次就删除存档、从头开始"));
		}, true);
		AddShadowText((Reset.Pos.X + Reset.Size.X * 0.56) * VirtualW, (Reset.Pos.Y + Reset.Size.Y * 0.33) * VirtualH, Reset.Size.X * 0.42 * VirtualW, Reset.Size.Y * 0.4 * VirtualH, TEXT("重置存档"), 20, CatUi::PaperText, true);
	}

	// 音量：滑块是那个音符，条是底板上画好的。拇指图按屏幕大小换算成界面单位。
	const FUiRect Bar = Rect(TEXT("SettingsBar"));
	const FUiRect Knob = Rect(TEXT("SettingsKnob"));
	const FVector2D Viewport = UWidgetLayoutLibrary::GetViewportSize(this) / FMath::Max(0.01f, UWidgetLayoutLibrary::GetViewportScale(this));
	FSliderStyle Style;
	FSlateBrush Empty;
	Empty.TintColor = FLinearColor::Transparent;
	Style.SetNormalBarImage(Empty);
	Style.SetHoveredBarImage(Empty);
	Style.SetDisabledBarImage(Empty);
	FSlateBrush Thumb;
	Thumb.SetResourceObject(LoadObject<UTexture2D>(nullptr, TEXT("/Game/Art/UI/T_SettingsKnob.T_SettingsKnob")));
	Thumb.ImageSize = Knob.Size * Viewport;
	Style.SetNormalThumbImage(Thumb);
	Style.SetHoveredThumbImage(Thumb);
	Style.SetDisabledThumbImage(Thumb);
	USlider* Slider = WidgetTree->ConstructWidget<USlider>(USlider::StaticClass());
	Slider->SetWidgetStyle(Style);
	Slider->SetValue(Meta->GetGame().Save.Volume);
	PlaceVirtual(Root->AddChildToCanvas(Slider), Bar.Pos.X * VirtualW, Knob.Pos.Y * VirtualH, Bar.Size.X * VirtualW, Knob.Size.Y * VirtualH);
	UMetaFloatHandler* Handler = NewObject<UMetaFloatHandler>(this);
	Handler->Handler = [Meta](float Value) { Meta->SetVolume(Value); };
	FloatHandlers.Add(Handler);
	Slider->OnValueChanged.AddDynamic(Handler, &UMetaFloatHandler::Run);
}

void UMetaWidget::BuildMap()
{
	// 地图用美术图（2026-11-11 定乙）：背景上原来的箭头已抹掉，节点摆在美术的格子上，箭头按我们的路线画。
	UMetaSubsystem* Meta = GetMeta();
	FMetaGame& Game = Meta->GetGame();
	AddBackground(FLinearColor::Black);
	AddArtImage(TEXT("MapBg"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));
	MapPointers.Reset();
	MapAge = 0.f;

	TMap<FName, FVector2D> Centers; // 节点 → 虚拟坐标
	for (const FMapNode& Node : Game.Config.Nodes)
	{
		if (const FUiRect* Rect = Ui.Find(FName(*(TEXT("MapNode_") + Node.Id.ToString()))))
		{
			Centers.Add(Node.Id, FVector2D(Rect->Pos.X * VirtualW, Rect->Pos.Y * VirtualH));
		}
	}
	const auto NodeAt = [&Game](const FCell& Cell) -> const FMapNode*
	{
		return Game.Config.Nodes.FindByPredicate([&Cell](const FMapNode& Node) { return Node.Col == Cell.Col && Node.Row == Cell.Row; });
	};
	const auto IconRect = [this](const TCHAR* Id) { const FUiRect* Found = Ui.Find(Id); return Found ? *Found : FUiRect(); };
	const auto PlaceIcon = [this, &IconRect](const TCHAR* Id, const FVector2D& Center, float Opacity, double Scale = 1.0) -> UImage*
	{
		const FUiRect Rect = IconRect(Id);
		const FVector2D Size(Rect.Size.X * VirtualW * Scale, Rect.Size.Y * VirtualH * Scale);
		const FVector2D Mid = Center + FVector2D(Rect.Pos.X * VirtualW, Rect.Pos.Y * VirtualH);
		UImage* Image = AddTextureImage(CatUi::Texture(TEXT("UI"), Id), Mid.X - Size.X * 0.5, Mid.Y - Size.Y * 0.5, Size.X, Size.Y);
		Image->SetRenderOpacity(Opacity);
		return Image;
	};

	// Boss 格的粉光垫在最底下
	for (const FMapNode& Node : Game.Config.Nodes)
	{
		if (Node.Type == TEXT("boss") && Centers.Contains(Node.Id))
		{
			PlaceIcon(TEXT("MapIconBossGlow"), Centers[Node.Id], 0.35f);
		}
	}

	// 箭头：美术图上裁下来的一支，按路线转角度摆在两格中间；走过的路亮，没走过的淡
	const FUiRect ArrowRect = IconRect(TEXT("MapArrow"));
	UTexture2D* ArrowTexture = CatUi::Texture(TEXT("UI"), TEXT("MapArrow"));
	for (const FMapEdge& Edge : Game.Config.Edges)
	{
		const FMapNode* From = NodeAt(Edge.From);
		const FMapNode* To = NodeAt(Edge.To);
		if (!From || !To || !Centers.Contains(From->Id) || !Centers.Contains(To->Id))
		{
			continue;
		}
		const FVector2D A = Centers[From->Id];
		const FVector2D B = Centers[To->Id];
		const FVector2D Mid = (A + B) * 0.5;
		const double W = ArrowRect.Size.X * VirtualW * 0.8, H = ArrowRect.Size.Y * VirtualH * 0.8;
		UImage* Arrow = AddTextureImage(ArrowTexture, Mid.X - W * 0.5, Mid.Y - H * 0.5, W, H);
		Arrow->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(B.Y - A.Y, B.X - A.X)));
		Arrow->SetRenderOpacity(Game.IsDone(From->Id) ? 0.95f : 0.5f);
	}

	for (const FMapNode& Node : Game.Config.Nodes)
	{
		if (!Centers.Contains(Node.Id))
		{
			continue;
		}
		const FVector2D Center = Centers[Node.Id];
		const bool bDone = Game.IsDone(Node.Id);
		const bool bSkipped = Game.IsSkipped(Node.Id);
		const bool bPlayable = Game.IsPlayable(Node.Id);
		const float Opacity = bSkipped ? 0.35f : 1.f;

		if (Node.Type == TEXT("start"))
		{
			PlaceIcon(TEXT("MapIconHome"), Center, 1.f);
		}
		else if (Node.Type == TEXT("chest"))
		{
			PlaceIcon(TEXT("MapIconChest"), Center, Opacity);
		}
		else if (Node.Type == TEXT("event"))
		{
			PlaceIcon(TEXT("MapIconEvent"), Center, Opacity);
		}
		else if (Node.Type == TEXT("elite"))
		{
			PlaceIcon(TEXT("MapIconElite"), Center, Opacity);
		}
		else if (Node.Type == TEXT("boss"))
		{
			PlaceIcon(TEXT("MapIconBoss"), Center, Opacity);
		}
		else if (Node.Type == TEXT("battle"))
		{
			// 关卡号写在格子下沿
			UTextBlock* Number = AddShadowText(Center.X - 40.0, Center.Y + 34.0, 80.0, 30.0, FString::FromInt(Node.Num), 17, CatUi::PaperText, true);
			Number->SetRenderOpacity(Opacity);
			if (!bDone && !bPlayable && !bSkipped)
			{
				PlaceIcon(TEXT("MapIconLock"), Center, 0.9f, 0.75);
			}
		}
		if (bDone && Node.Type != TEXT("start"))
		{
			PlaceIcon(TEXT("MapIconDone"), Center, 0.9f, 0.7);
		}
		if (bPlayable)
		{
			// 可以去的格子头上一支朝下的箭头，上下跳
			const double W = ArrowRect.Size.X * VirtualW * 1.1, H = ArrowRect.Size.Y * VirtualH * 1.1;
			UImage* Pointer = AddTextureImage(ArrowTexture, Center.X - W * 0.5, Center.Y - 100.0 - H * 0.5, W, H);
			Pointer->SetRenderTransformAngle(90.f);
			Pointer->SetColorAndOpacity(FLinearColor(1.f, 0.85f, 0.4f, 1.f));
			MapPointers.Add(Pointer);
		}
		UButton* Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Hit->SetStyle(CatUi::EmptyButton());
		PlaceVirtual(Root->AddChildToCanvas(Hit), Center.X - 70.0, Center.Y - 62.0, 140.0, 124.0);
		const FName Id = Node.Id;
		const FName Type = Node.Type;
		UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
		Handler->Handler = [this, Meta, Id, Type, bPlayable, bDone, bSkipped]()
		{
			if (bPlayable)
			{
				Meta->ClickNode(Id);
			}
			else if (Type == TEXT("start"))
			{
				ShowToast(TEXT("这里是出发的地方"));
			}
			else if (bDone)
			{
				ShowToast(TEXT("这一格已经走过了"));
			}
			else if (bSkipped)
			{
				ShowToast(TEXT("分岔路口只能选择一条路，未走过的路便不能再涉足"));
			}
			else
			{
				ShowToast(TEXT("先通关前面的格子"));
			}
		};
		ClickHandlers.Add(Handler);
		Hit->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
	}

	AddShadowText(48.0, 34.0, 600.0, 50.0, TEXT("第一章 · 水大陆"), 26, CatUi::PaperText);
	AddCoinBadge(48.0, 88.0);
	const FUiRect Exit = IconRect(TEXT("MapExit"));
	AddArtButton(TEXT("MapExit"), Exit.Pos, Exit.Size, [Meta]() { Meta->ShowScreen(ECatScreen::Home); }, true);
}

namespace
{
	// 成长树的 7 条线：美术的 7 个图标各管一条
	struct FTreeBranch
	{
		const TCHAR* Icon;
		const TCHAR* Name;
		FName Kind;
		FName Buff;
		TOptional<EElement> Elite;
	};

	TArray<FTreeBranch> TreeBranches()
	{
		return {
			{ TEXT("TreeAtk"), TEXT("攻击"), TEXT("buff"), TEXT("atk"), {} },
			{ TEXT("TreeHp"), TEXT("生命"), TEXT("buff"), TEXT("hp"), {} },
			{ TEXT("TreeSpeed"), TEXT("攻速"), TEXT("buff"), TEXT("speed"), {} },
			{ TEXT("TreeCard"), TEXT("地形卡"), TEXT("card"), NAME_None, {} },
			{ TEXT("TreeWind"), TEXT("风精英猫"), TEXT("elite"), NAME_None, EElement::Wind },
			{ TEXT("TreeFire"), TEXT("火精英猫"), TEXT("elite"), NAME_None, EElement::Fire },
			{ TEXT("TreeWater"), TEXT("水精英猫"), TEXT("elite"), NAME_None, EElement::Water },
		};
	}

	bool InBranch(const FTreeItem& Item, const FTreeBranch& Branch)
	{
		if (Branch.Kind == TEXT("card"))
		{
			return Item.Kind == TEXT("card") || Item.Kind == TEXT("carduse");
		}
		if (Branch.Kind == TEXT("elite"))
		{
			return Item.Kind == TEXT("elite") && Item.Elite == Branch.Elite;
		}
		return Item.Kind == Branch.Kind && Item.Buff == Branch.Buff;
	}
}

void UMetaWidget::BuildTree()
{
	UMetaSubsystem* Meta = GetMeta();
	FMetaGame& Game = Meta->GetGame();
	AddBackground(FLinearColor::Black);
	AddArtImage(TEXT("TreeBg"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));
	const auto Rect = [this](const TCHAR* Id) { const FUiRect* Found = Ui.Find(Id); return Found ? *Found : FUiRect(); };

	const TArray<FTreeBranch> Branches = TreeBranches();
	TreeBranch = FMath::Clamp(TreeBranch, 0, Branches.Num() - 1);
	for (int32 Index = 0; Index < Branches.Num(); ++Index)
	{
		const FTreeBranch& Branch = Branches[Index];
		int32 Owned = 0, Total = 0;
		bool bCanBuy = false;
		for (const FTreeItem& Item : Game.Config.Tree)
		{
			if (InBranch(Item, Branch))
			{
				++Total;
				Owned += Game.IsTreeOwned(Item) ? 1 : 0;
				bCanBuy |= Game.CanBuyTree(Item);
			}
		}
		const FUiRect Icon = Rect(Branch.Icon);
		UButton* IconButton = AddArtButton(Branch.Icon, Icon.Pos, Icon.Size, [this, Index]()
		{
			TreeBranch = Index;
			Rebuild();
		}, true);
		// 没得买也没学满的线暗一点；选中的线稍微放大
		IconButton->SetRenderOpacity(bCanBuy || Owned == Total || Index == TreeBranch ? 1.f : 0.6f);
		IconButton->SetRenderScale(Index == TreeBranch ? FVector2D(1.08, 1.08) : FVector2D(1.0, 1.0));
		const FString Progress = Owned == Total ? TEXT("已学满") : FString::Printf(TEXT("%d / %d"), Owned, Total);
		AddShadowText(Icon.Pos.X * VirtualW, (Icon.Pos.Y + Icon.Size.Y) * VirtualH - 6.0, Icon.Size.X * VirtualW, 28.0, Progress, 14, CatUi::PaperText, true);
	}

	// 选中那条线的纸条：每一级的效果、价格和状态，下面是学习按钮
	const FTreeBranch& Branch = Branches[TreeBranch];
	const double PanelX = 70.0, PanelY = 470.0, PanelW = 760.0, PanelH = 400.0;
	AddArtImage(TEXT("StoryCaption"), FVector2D(PanelX / VirtualW, PanelY / VirtualH), FVector2D(PanelW / VirtualW, PanelH / VirtualH));
	AddStoryText(PanelX + 60.0, PanelY + 40.0, 500.0, 44.0, Branch.Name, 26, CatUi::Accent);
	const FTreeItem* Next = nullptr;
	double Y = PanelY + 92.0;
	for (const FTreeItem& Item : Game.Config.Tree)
	{
		if (!InBranch(Item, Branch))
		{
			continue;
		}
		const bool bOwned = Game.IsTreeOwned(Item);
		if (!bOwned && !Next)
		{
			Next = &Item;
		}
		const FString State = bOwned ? TEXT("已学会") : FString::Printf(TEXT("%d 碎片"), Item.Price);
		AddStoryText(PanelX + 60.0, Y, 380.0, 30.0, Item.Label, 15, bOwned ? CatUi::Muted : CatUi::Ink);
		AddStoryText(PanelX + 440.0, Y, 240.0, 30.0, State, 15, bOwned ? CatUi::Muted : CatUi::Ink)->SetJustification(ETextJustify::Right);
		Y += 30.0;
	}
	if (Next)
	{
		const bool bCan = Game.CanBuyTree(*Next);
		const FString Why = Game.Save.Coins < Next->Price ? FString::Printf(TEXT("碎片不够，还差 %d"), Next->Price - Game.Save.Coins) : FString(TEXT("要先学会前面那一项"));
		const FName Id = Next->Id;
		UButton* Learn = AddButton(PanelX + PanelW - 330.0, PanelY + PanelH - 78.0, 270.0, 52.0, FString::Printf(TEXT("学习「%s」"), *Next->Label), FLinearColor::White, [this, Meta, Id, bCan, Why]()
		{
			if (bCan)
			{
				Meta->BuyTree(Id);
				ShowToast(TEXT("学会了"));
			}
			else
			{
				ShowToast(Why);
			}
		}, true, 15);
		Learn->SetRenderOpacity(bCan ? 1.f : 0.6f);
	}
	AddCoinBadge(1380.0, 820.0);
	const FUiRect Exit = Rect(TEXT("TreeExit"));
	AddArtButton(TEXT("TreeExit"), Exit.Pos, Exit.Size, [Meta]() { Meta->ShowScreen(ECatScreen::Home); }, true);
}

void UMetaWidget::BuildCodex()
{
	UMetaSubsystem* Meta = GetMeta();
	FMetaGame& Game = Meta->GetGame();
	AddBackground(FLinearColor::Black);
	AddArtImage(TEXT("CodexBg"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));
	AddStoryText(190.0, 70.0, 700.0, 50.0, FString::Printf(TEXT("图鉴　%d / 21"), Game.Save.Codex.Num()), 26, CatUi::Accent);

	const EElement Elements[] = { EElement::Fire, EElement::Wind, EElement::Water };
	const TCHAR* Names[] = { TEXT("火"), TEXT("风"), TEXT("水") };
	const TCHAR* Arts[] = { TEXT("fire"), TEXT("wind"), TEXT("water") };
	const double CellW = 124.0, CellH = 168.0, StartX = 290.0;
	// 一格：单位图 + 名字；没见过的画成剪影
	const auto Cell = [this](double X, double Y, const FString& Art, const FString& Label, bool bSeen)
	{
		UTexture2D* Texture = CatUi::Texture(TEXT("Units"), Art);
		const double Box = 112.0;
		double W = Box, H = Box;
		if (Texture && Texture->GetSizeY() > 0)
		{
			const double Aspect = (double)Texture->GetSizeX() / Texture->GetSizeY();
			W = Aspect >= 1.0 ? Box : Box * Aspect;
			H = Aspect >= 1.0 ? Box / Aspect : Box;
		}
		UImage* Image = AddTextureImage(Texture, X + (CellW - W) * 0.5, Y + (Box - H), W, H);
		if (!bSeen)
		{
			Image->SetColorAndOpacity(FLinearColor(0.02f, 0.02f, 0.02f, 0.32f));
		}
		AddStoryText(X - 10.0, Y + Box + 6.0, CellW + 20.0, 30.0, bSeen ? Label : FString(TEXT("？？？")), 14, bSeen ? CatUi::Ink : CatUi::Muted, true);
	};
	const auto Row = [&](double Y, const FString& Title, ESide Side)
	{
		AddStoryText(190.0, Y + 50.0, 90.0, 40.0, Title, 18, CatUi::Accent);
		for (int32 Index = 0; Index < 3; ++Index)
		{
			for (int32 UnitLevel = 1; UnitLevel <= 3; ++UnitLevel)
			{
				const double X = StartX + (Index * 3 + UnitLevel - 1) * CellW;
				const bool bSeen = Game.HasCodex(FMetaGame::CodexId(Side, Elements[Index], UnitLevel));
				const FString Art = Side == ESide::Player ? FString::Printf(TEXT("Cat_%s_%d"), Arts[Index], UnitLevel) : FString::Printf(TEXT("Monster_%s_%d"), Arts[Index], UnitLevel);
				const FString Label = FString::Printf(TEXT("%s%s Lv%d"), Names[Index], Side == ESide::Player ? TEXT("猫") : TEXT("精灵"), UnitLevel);
				Cell(X, Y, Art, Label, bSeen);
			}
		}
	};
	Row(140.0, TEXT("猫猫"), ESide::Player);
	Row(330.0, TEXT("精灵"), ESide::Enemy);
	AddStoryText(190.0, 570.0, 90.0, 40.0, TEXT("首领"), 18, CatUi::Accent);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const bool bSeen = Game.HasCodex(FMetaGame::BossCodexId(Elements[Index]));
		Cell(StartX + Index * CellW, 520.0, FString::Printf(TEXT("Monster_%s_3"), Arts[Index]), FString::Printf(TEXT("%s之龙"), Names[Index]), bSeen);
	}
	const FUiRect* Exit = Ui.Find(TEXT("CodexExit"));
	if (Exit)
	{
		AddArtButton(TEXT("CodexExit"), Exit->Pos, Exit->Size, [Meta]() { Meta->ShowScreen(ECatScreen::Home); }, true);
	}
}

void UMetaWidget::BuildBook()
{
	// 剧情回顾：开场动画加剧情表里的每一段，按剧情表的顺序排成格子。看过的显示第一张图和标题，点开重看；
	// 没看过的灰着画个问号（2026-11-19 试玩反馈）
	UMetaSubsystem* Meta = GetMeta();
	FMetaGame& Game = Meta->GetGame();
	AddArtImage(TEXT("StoryPaper"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));
	AddStoryText(0.0, 36.0, VirtualW, 60.0, TEXT("剧情回顾"), 28, CatUi::Accent, true);
	AddButton(40.0, 36.0, 130.0, 52.0, TEXT("返回"), Button, [Meta]() { Meta->ShowScreen(ECatScreen::Home); }, true, 15);

	struct FBookItem
	{
		FName Id; // NAME_None 是开场动画
		FString Title;
		FString Image;
		bool bSeen = false;
	};
	TArray<FBookItem> Items;
	Items.Add({ NAME_None, TEXT("开场动画"), FString(), Game.Save.bIntroDone });
	for (const FName& Id : Game.Config.StoryOrder)
	{
		const FStoryEntry* Entry = Game.Config.Stories.Find(Id);
		if (Entry)
		{
			Items.Add({ Id, Entry->Title, Entry->Images.Num() > 0 ? Entry->Images[0] : FString(), Meta->HasSeenStory(Id) });
		}
	}

	const int32 Cols = 7;
	const double CellW = 200.0, CellH = 236.0, ThumbW = 176.0, ThumbH = 132.0;
	const double StartX = (VirtualW - Cols * CellW) * 0.5, StartY = 130.0;
	const FLinearColor Card = FLinearColor::FromSRGBColor(FColor(0xE6, 0xDC, 0xC8));
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		const FBookItem& Item = Items[Index];
		const double X = StartX + (Index % Cols) * CellW + (CellW - ThumbW) * 0.5;
		const double Y = StartY + (Index / Cols) * CellH;
		AddBox(X + 5.0, Y + 6.0, ThumbW, ThumbH, FLinearColor(0.15f, 0.1f, 0.06f, 0.22f));
		AddBox(X, Y, ThumbW, ThumbH, Item.bSeen ? Card : Locked);
		if (Item.bSeen)
		{
			// 缩略图：剧情第一张图，开场动画用标题页的图；没有图的（序章）只写标题
			UTexture2D* Thumb = Item.Id.IsNone() ? CatUi::Texture(TEXT("UI"), TEXT("TitleBg")) : (Item.Image.IsEmpty() ? nullptr : CatUi::Texture(TEXT("Story"), Item.Image));
			if (Thumb && Thumb->GetSizeY() > 0)
			{
				// 铺满格子：竖版漫画页取最上面一截（第一格），横图取中间
				const double Aspect = (double)Thumb->GetSizeX() / Thumb->GetSizeY();
				const double BoxAspect = (ThumbW - 8.0) / (ThumbH - 8.0);
				FVector2f UvMin(0.f, 0.f), UvMax(1.f, 1.f);
				if (Aspect < BoxAspect)
				{
					UvMax.Y = (float)(Aspect / BoxAspect);
				}
				else
				{
					const float Keep = (float)(BoxAspect / Aspect);
					UvMin.X = (1.f - Keep) * 0.5f;
					UvMax.X = UvMin.X + Keep;
				}
				UImage* Image = AddTextureImage(Thumb, X + 4.0, Y + 4.0, ThumbW - 8.0, ThumbH - 8.0);
				FSlateBrush Brush = Image->GetBrush();
				Brush.SetUVRegion(FBox2f(UvMin, UvMax));
				Image->SetBrush(Brush);
			}
			else
			{
				AddStoryText(X, Y + ThumbH * 0.5 - 20.0, ThumbW, 40.0, Item.Title, 18, CatUi::Accent, true);
			}
		}
		else
		{
			AddStoryText(X, Y + ThumbH * 0.5 - 30.0, ThumbW, 60.0, TEXT("？"), 36, CatUi::Muted, true);
		}
		AddStoryText(X - 12.0, Y + ThumbH + 10.0, ThumbW + 24.0, 34.0, Item.bSeen ? Item.Title : FString(TEXT("？？？")), 15, Item.bSeen ? CatUi::Ink : CatUi::Muted, true);

		UButton* Hit = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Hit->SetStyle(CatUi::EmptyButton());
		PlaceVirtual(Root->AddChildToCanvas(Hit), X, Y, ThumbW, ThumbH + 44.0);
		const FName Id = Item.Id;
		const bool bSeen = Item.bSeen;
		UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
		Handler->Handler = [this, Meta, Id, bSeen]()
		{
			if (!bSeen)
			{
				ShowToast(TEXT("还没看过这一段"));
			}
			else if (Id.IsNone())
			{
				Meta->ReplayOpening();
			}
			else
			{
				Meta->ShowStory(Id, [Meta]() { Meta->ShowScreen(ECatScreen::Book); });
			}
		};
		ClickHandlers.Add(Handler);
		Hit->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
	}
}

void UMetaWidget::BuildDeck()
{
	// 三选一地形卡：纸底，卡面用战斗里书签的图
	UMetaSubsystem* Meta = GetMeta();
	AddArtImage(TEXT("StoryPaper"), FVector2D(0.0, 0.0), FVector2D(1.0, 1.0));
	AddStoryText(300.0, 120.0, 1000.0, 60.0, TEXT("选一张地形卡带进这一关"), 28, CatUi::Ink, true);
	const TArray<ECard>& Deck = Meta->GetDeck();
	const double W = 300.0, Gap = 60.0, CardH = 380.0;
	const double Total = Deck.Num() * W + FMath::Max(0, Deck.Num() - 1) * Gap;
	double X = (VirtualW - Total) * 0.5;
	for (ECard Card : Deck)
	{
		const TCHAR* Art = Card == ECard::Water ? TEXT("BtnWater") : Card == ECard::High ? TEXT("BtnHigh") : Card == ECard::Lava ? TEXT("BtnLava") : Card == ECard::Grass ? TEXT("BtnGrass") : Card == ECard::Rift ? TEXT("BtnRift") : nullptr;
		UTexture2D* Texture = Art ? CatUi::Texture(TEXT("Level"), Art) : nullptr;
		UButton* Btn = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		Btn->SetStyle(Texture ? CatUi::ImageButton(Texture) : CatUi::PaperButton());
		double ArtW = W * 0.8, ArtH = CardH;
		if (Texture && Texture->GetSizeY() > 0)
		{
			const double Aspect = (double)Texture->GetSizeX() / Texture->GetSizeY();
			ArtH = FMath::Min(CardH, W * 0.9 / Aspect);
			ArtW = ArtH * Aspect;
		}
		else
		{
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetFont(CatUi::Font(24));
			Label->SetColorAndOpacity(FSlateColor(CatUi::Ink));
			Label->SetText(FText::FromString(TEXT("交换")));
			Btn->AddChild(Label);
		}
		PlaceVirtual(Root->AddChildToCanvas(Btn), X + (W - ArtW) * 0.5, 230.0 + (CardH - ArtH) * 0.5, ArtW, ArtH);
		UBattleClickHandler* Handler = NewObject<UBattleClickHandler>(this);
		Handler->Handler = [Meta, Card]() { Meta->ChooseCard(Card); };
		ClickHandlers.Add(Handler);
		Btn->OnClicked.AddDynamic(Handler, &UBattleClickHandler::Run);
		FxHandlers.Add(CatUi::AddFx(Btn, this));
		AddStoryText(X, 640.0, W, 40.0, CardName(Card), 20, CatUi::Ink, true);
		X += W + Gap;
	}
}

void UMetaWidget::BuildGm()
{
	UMetaSubsystem* Meta = GetMeta();
	AddBackground(Paper);
	AddHeader(TEXT("GM"));
	AddButton(120.0, 110.0, 240.0, 60.0, TEXT("加 1000 碎片"), Button, [Meta]() { Meta->AddCoins(1000); });
	AddButton(380.0, 110.0, 240.0, 60.0, TEXT("重置存档"), Button, [Meta]() { Meta->ResetSave(); });
	AddText(120.0, 200.0, 400.0, 36.0, TEXT("跳关"), 13, Ink);
	double X = 120.0, Y = 244.0;
	UBattleSubsystem* Battles = GetGameInstance()->GetSubsystem<UBattleSubsystem>();
	for (const FName& Level : Battles->GetLevelOrder())
	{
		AddButton(X, Y, 180.0, 60.0, Level.ToString(), Button, [Meta, Level]() { Meta->StartLevel(Level, TOptional<ECard>(ECard::Rift)); });
		X += 196.0;
		if (X > 1300.0)
		{
			X = 120.0;
			Y += 76.0;
		}
	}
}
