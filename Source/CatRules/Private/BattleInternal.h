// 规则模块内部共用的小工具。

#pragma once

#include "BattleTypes.h"

namespace CatRules
{
	// 与 demo 的格子遍历顺序一致，AI 平分时的先后取决于它。
	inline const FCell Dirs[4] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };

	// 与 JS 的 Math.round 一致：.5 向正无穷取整。
	inline int32 JsRound(double Value)
	{
		return FMath::FloorToInt32(Value + 0.5);
	}

	inline ETerrain CardTerrain(ECard Card)
	{
		switch (Card)
		{
		case ECard::Water: return ETerrain::Water;
		case ECard::High: return ETerrain::High;
		case ECard::Lava: return ETerrain::Lava;
		case ECard::Grass: return ETerrain::Grass;
		case ECard::Rift: return ETerrain::Rift;
		default: return ETerrain::None;
		}
	}
}
