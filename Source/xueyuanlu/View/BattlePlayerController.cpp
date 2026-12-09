#include "View/BattlePlayerController.h"

#include "Blueprint/UserWidget.h"
#include "Engine/GameInstance.h"
#include "InputCoreTypes.h"
#include "Meta/MetaSubsystem.h"
#include "Meta/MetaWidget.h"
#include "View/BattleView.h"
#include "View/BattleWidget.h"

ABattlePlayerController::ABattlePlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
}

void ABattlePlayerController::BeginPlay()
{
	Super::BeginPlay();
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);

	Widget = CreateWidget<UBattleWidget>(this, UBattleWidget::StaticClass());
	if (Widget)
	{
		Widget->AddToViewport(0);
	}
	MetaWidget = CreateWidget<UMetaWidget>(this, UMetaWidget::StaticClass());
	if (MetaWidget)
	{
		MetaWidget->AddToViewport(10);
	}
}

void ABattlePlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	const UMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaSubsystem>();
	if (!View || !Meta || Meta->GetScreen() != ECatScreen::Battle)
	{
		return;
	}
	if (WasInputKeyJustPressed(EKeys::RightMouseButton))
	{
		View->ClearSelection();
	}
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		FVector Origin, Direction;
		float MouseX = 0.f, MouseY = 0.f;
		if (GetMousePosition(MouseX, MouseY) && DeprojectMousePositionToWorld(Origin, Direction) && Direction.Z < -KINDA_SMALL_NUMBER)
		{
			View->ClickScreen(FVector2D(MouseX, MouseY), Origin + Direction * (-Origin.Z / Direction.Z), this);
		}
	}
}
