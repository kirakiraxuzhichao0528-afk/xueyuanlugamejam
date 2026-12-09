#include "View/BattleHud.h"

#include "Battle.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "View/BattlePlayerController.h"
#include "View/BattleView.h"
#include "View/PaperUnitActor.h"
#include "View/CatUiStyle.h"
#include "Engine/Texture2D.h"

namespace
{
	const float BarWidth = 0.045f;  // 占屏幕宽度的比例
	const float BarHeight = 0.0075f;
	const float FloaterRise = 0.05f;
	const float FloaterSeconds = 1.5f;
}

void ABattleHud::DrawBars(const FVector& World, double RaiseCells, double HpRatio, double AtbRatio, bool bEnemy, const FString& Label)
{
	FVector Screen = Canvas->Project(World + FVector(0, 0, RaiseCells));
	const float Width = Canvas->ClipX * BarWidth;
	const float Height = FMath::Max(3.f, Canvas->ClipY * BarHeight);
	const float Left = Screen.X - Width * 0.5f;
	const float Top = Screen.Y;

	DrawRect(FLinearColor(0.02f, 0.02f, 0.02f, 0.7f), Left - 1.f, Top - 1.f, Width + 2.f, Height * 2.f + 3.f);
	DrawRect(bEnemy ? FLinearColor(0.75f, 0.08f, 0.06f) : FLinearColor(0.15f, 0.6f, 0.1f), Left, Top, Width * (float)FMath::Clamp(HpRatio, 0.0, 1.0), Height);
	if (AtbRatio >= 0.0)
	{
		DrawRect(FLinearColor(0.22f, 0.2f, 0.75f), Left, Top + Height + 1.f, Width * (float)FMath::Clamp(AtbRatio, 0.0, 1.0), Height);
	}
	if (!Label.IsEmpty())
	{
		float TextWidth = 0.f, TextHeight = 0.f;
		UFont* Font = GEngine->GetSmallFont();
		GetTextSize(Label, TextWidth, TextHeight, Font);
		DrawText(Label, FLinearColor::Black, Screen.X - TextWidth * 0.5f, Top - TextHeight - 1.f, Font);
	}
}

void ABattleHud::DrawHUD()
{
	Super::DrawHUD();
	ABattlePlayerController* Controller = Cast<ABattlePlayerController>(PlayerOwner);
	ABattleView* View = Controller ? Controller->GetView() : nullptr;
	FBattle* Battle = View ? View->GetBattle() : nullptr;
	if (!Battle)
	{
		return;
	}
	const FBattleState& State = Battle->GetState();
	const double Full = Battle->GetRules().AtbFull;
	const double Cell = View->CellToWorld(FCell{ 1, 0 }).Y - View->CellToWorld(FCell{ 0, 0 }).Y;

	for (const FUnit& Unit : State.Units)
	{
		APaperUnitActor* Actor = View->FindUnitActor(Unit.Id);
		if (!Actor)
		{
			continue;
		}
		// 血条贴着图的头顶，不写等级和数字
		DrawBars(Actor->GetHeadWorld(), Cell * 0.08, (double)Unit.Hp / Unit.MaxHp, (double)Unit.Atb / Full, Unit.Side == ESide::Enemy, FString());
		// 我方的猫行动条满了：头顶一个上下跳的粉色感叹号（地图美术里的那个）
		if (Unit.Side == ESide::Player && Unit.Atb >= Full && State.Result == EBattleResult::Ongoing)
		{
			if (!ReadyIcon)
			{
				ReadyIcon = CatUi::Texture(TEXT("UI"), TEXT("MapIconElite"));
			}
			if (ReadyIcon)
			{
				const FVector Head = Canvas->Project(Actor->GetHeadWorld() + FVector(0, 0, Cell * 0.08));
				const float IconH = Canvas->ClipY * 0.06f;
				const float IconW = IconH * ReadyIcon->GetSizeX() / FMath::Max(1, ReadyIcon->GetSizeY());
				const float Bob = FMath::Abs(FMath::Sin(GetWorld()->GetTimeSeconds() * 5.0)) * Canvas->ClipY * 0.01f;
				DrawTexture(ReadyIcon, Head.X - IconW * 0.5f, Head.Y - IconH - Canvas->ClipY * 0.012f - Bob, IconW, IconH, 0.f, 0.f, 1.f, 1.f, FLinearColor::White, BLEND_Translucent);
			}
		}
	}
	// 敌人的意图：从它脚下连一条线到目标格，红是攻击，橙是移动，粉是合成。
	for (const FUnit& Unit : State.Units)
	{
		if (Unit.Side != ESide::Enemy || !Unit.Intent.bLocked || Unit.Intent.Type == EUnitIntent::None)
		{
			continue;
		}
		APaperUnitActor* Actor = View->FindUnitActor(Unit.Id);
		if (!Actor)
		{
			continue;
		}
		const FVector From = Canvas->Project(Actor->GetActorLocation());
		const FVector To = Canvas->Project(View->CellToWorld(Unit.Intent.Cell));
		const FLinearColor Color = Unit.Intent.Type == EUnitIntent::Attack ? FLinearColor(0.9f, 0.05f, 0.03f) : (Unit.Intent.Type == EUnitIntent::Merge ? FLinearColor(0.9f, 0.2f, 0.45f) : FLinearColor(1.f, 0.45f, 0.02f));
		const float Thickness = FMath::Max(2.f, Canvas->ClipY * 0.004f);
		DrawLine(From.X, From.Y, To.X, To.Y, Color, Thickness);
		const float Dot = Thickness * 3.f;
		DrawRect(Color, To.X - Dot * 0.5f, To.Y - Dot * 0.5f, Dot, Dot);
	}

	if (Battle->GetLevel().bHasPlayerBase)
	{
		DrawBars(View->BaseWorld(ESide::Player), Cell * 1.3, (double)State.PlayerBaseHp / State.PlayerBaseMaxHp, State.PlayerBaseAtb / Full, false, FString());
	}
	DrawBars(View->BaseWorld(ESide::Enemy), Cell * 1.3, (double)State.EnemyBaseHp / State.EnemyBaseMaxHp, State.EnemyBaseAtb / Full, true, FString());

	FVector2D GuideCanvas;
	bool bGuideUi = false;
	if (View->GetGuidePoint(GuideCanvas, bGuideUi))
	{
		// 引导手指：一个上下浮动的金色箭头。手指图到了再换。
		const FBattleArt& Art = View->GetArt();
		const FVector2D ViewOrigin = Art.Center - Art.ViewSize * 0.5;
		const float Bob = FMath::Sin(GetWorld()->GetTimeSeconds() * 6.0) * Canvas->ClipY * 0.008f;
		float X = (float)((GuideCanvas.X - ViewOrigin.X) / Art.ViewSize.X) * Canvas->ClipX;
		float Y = (float)((GuideCanvas.Y - ViewOrigin.Y) / Art.ViewSize.Y) * Canvas->ClipY + Bob;
		if (!bGuideUi)
		{
			// 指棋盘上的东西时跟着相机走
			const FVector OnScreen = Canvas->Project(Art.GroundFromCanvas(GuideCanvas));
			X = OnScreen.X;
			Y = OnScreen.Y + Bob;
		}
		const float Size = Canvas->ClipY * 0.04f;
		const float Thick = FMath::Max(3.f, Canvas->ClipY * 0.006f);
		const FLinearColor Gold(1.f, 0.65f, 0.02f);
		DrawLine(X, Y - Size * 1.6f, X, Y, Gold, Thick);
		DrawLine(X, Y, X - Size * 0.5f, Y - Size * 0.6f, Gold, Thick);
		DrawLine(X, Y, X + Size * 0.5f, Y - Size * 0.6f, Gold, Thick);
	}

	UFont* Font = GEngine->GetMediumFont();
	for (const FBattleFloater& Floater : View->GetFloaters())
	{
		FVector Screen = Canvas->Project(Floater.World + FVector(0, 0, Cell * 0.6));
		const float Ratio = Floater.Age / FloaterSeconds;
		FLinearColor Color = Floater.Color;
		Color.A = 1.f - Ratio;
		float TextWidth = 0.f, TextHeight = 0.f;
		GetTextSize(Floater.Text, TextWidth, TextHeight, Font);
		DrawText(Floater.Text, Color, Screen.X - TextWidth * 0.5f, Screen.Y - Canvas->ClipY * FloaterRise * Ratio, Font);
	}
}
