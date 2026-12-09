// 把 DataTable 翻译成规则层用的普通结构。规则层读不到 UE 资源，只认这里交给它的数据。

#pragma once

#include "CoreMinimal.h"
#include "BattleTypes.h"

DECLARE_LOG_CATEGORY_EXTERN(LogCat, Log, All);

struct FBattleData
{
	FRulesConfig Rules;
	TMap<FName, FLevelConfig> Levels;
	TArray<FName> LevelOrder;

	// 读全部 DataTable。缺表、缺行、认不出的名字都报错并返回假。
	bool Load(FString& OutError);
};

namespace CatData
{
	TOptional<EElement> ParseElement(const FString& Name);
	TOptional<ECard> ParseCard(const FString& Name);
}
