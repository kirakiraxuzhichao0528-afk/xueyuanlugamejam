#include "View/WhiteboxGameMode.h"

#include "Meta/MetaSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "View/BattleHud.h"
#include "View/BattlePlayerController.h"
#include "View/BattleView.h"

AWhiteboxGameMode::AWhiteboxGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ABattlePlayerController::StaticClass();
	HUDClass = ABattleHud::StaticClass();
}

void AWhiteboxGameMode::StartPlay()
{
	Super::StartPlay();

	ABattleView* View = GetWorld()->SpawnActor<ABattleView>();
	if (ABattlePlayerController* Controller = Cast<ABattlePlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		Controller->SetView(View);
	}

	FString Level;
	int32 Seed = 0;
	FParse::Value(FCommandLine::Get(), TEXT("CatLevel="), Level);
	FParse::Value(FCommandLine::Get(), TEXT("CatSeed="), Seed);
	if (UMetaSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaSubsystem>())
	{
		Meta->Begin(Level.IsEmpty() ? NAME_None : FName(*Level), Seed);
	}
}
