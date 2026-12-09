#include "Dev/DevShotSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

void UDevShotSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	float Seconds = 0.f;
	if (FParse::Value(FCommandLine::Get(), TEXT("DevShot="), Seconds) && Seconds > 0.f)
	{
		Remaining = Seconds;
		FParse::Value(FCommandLine::Get(), TEXT("DevCmds="), DevCmds, false);
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UDevShotSubsystem::Tick));
	}
}

void UDevShotSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

bool UDevShotSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!World)
	{
		return true;
	}
	Remaining -= DeltaTime;
	const float DevCmdsBefore = 1.5f;
	if (!bCmdsRun && !DevCmds.IsEmpty() && Remaining <= DevCmdsBefore)
	{
		bCmdsRun = true;
		TArray<FString> Commands;
		DevCmds.ParseIntoArray(Commands, TEXT(";"), true);
		for (const FString& Command : Commands)
		{
			GEngine->Exec(World, *Command.TrimStartAndEnd());
		}
	}
	if (!bShotTaken && Remaining <= 0.f)
	{
		bShotTaken = true;
		FScreenshotRequest::RequestScreenshot(FPaths::ProjectSavedDir() / TEXT("Screenshots/DevShot.png"), true, false);
		return true;
	}
	if (bShotTaken)
	{
		ExitDelay -= DeltaTime;
		if (ExitDelay <= 0.f)
		{
			UKismetSystemLibrary::QuitGame(World, nullptr, EQuitPreference::Quit, false);
			return false;
		}
	}
	return true;
}
