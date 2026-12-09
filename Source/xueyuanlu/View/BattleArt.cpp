#include "View/BattleArt.h"

#include "Battle/BattleRows.h"
#include "Engine/DataTable.h"

bool LoadUiLayout(TMap<FName, FUiRect>& Out)
{
	const UDataTable* Table = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_UiLayout.DT_UiLayout"));
	if (!Table)
	{
		return false;
	}
	Out.Reset();
	Table->ForeachRow<FCatUiRow>(TEXT("Ui"), [&Out](const FName& Name, const FCatUiRow& Row)
	{
		Out.Add(Name, FUiRect{ FName(*Row.Space), FVector2D(Row.X, Row.Y), FVector2D(Row.W, Row.H) });
	});
	return true;
}

bool FBattleArt::Load(FString& OutError)
{
	const UDataTable* LayerTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_ArtLayers.DT_ArtLayers"));
	const UDataTable* BoardTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Boards.DT_Boards"));
	const UDataTable* ViewTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_View.DT_View"));
	if (!LayerTable || !BoardTable || !ViewTable)
	{
		OutError = TEXT("读不到 DT_ArtLayers、DT_Boards 或 DT_View");
		return false;
	}

	Layers.Reset();
	LayerTable->ForeachRow<FCatArtLayerRow>(TEXT("BattleArt"), [this](const FName& Name, const FCatArtLayerRow& Row)
	{
		FArtLayer Layer;
		Layer.Id = Name;
		Layer.Kind = FName(*Row.Kind);
		Layer.Group = FName(*Row.Group);
		Layer.Pos = FVector2D(Row.X, Row.Y);
		Layer.Size = FVector2D(Row.W, Row.H);
		Layer.Order = Row.Order;
		Layer.CellX = Row.CellX;
		Layer.FootY = Row.FootY;
		Layers.Add(Layer);
	});
	Layers.Sort([](const FArtLayer& A, const FArtLayer& B) { return A.Order < B.Order; });

	Boards.Reset();
	BoardTable->ForeachRow<FCatBoardRow>(TEXT("BattleArt"), [this](const FName& Name, const FCatBoardRow& Row)
	{
		FArtBoard Board;
		Board.Texture = FName(*Row.Texture);
		Board.Origin = FVector2D(Row.X0, Row.Y0);
		Board.Cell = FVector2D(Row.CellW, Row.CellH);
		Board.PlayerNudge = FVector2D(Row.PlayerDX, Row.PlayerDY);
		Board.EnemyNudge = FVector2D(Row.EnemyDX, Row.EnemyDY);
		Boards.Add(Name, Board);
	});

	Castles.Reset();
	if (const UDataTable* CastleTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_Castles.DT_Castles")))
	{
		CastleTable->ForeachRow<FCatCastleRow>(TEXT("BattleArt"), [this](const FName& Name, const FCatCastleRow& Row)
		{
			FCastleArt Castle;
			Castle.Id = Name;
			Castle.Side = FName(*Row.Side);
			Castle.Tier = Row.Tier;
			Castle.bShadow = Row.Part == TEXT("shadow");
			Castle.Offset = FVector2D(Row.OffsetX, Row.OffsetY);
			Castle.Size = FVector2D(Row.W, Row.H);
			Castle.Corner = FVector2D(Row.CornerX, Row.CornerY);
			Castles.Add(Castle);
		});
	}
	LoadUiLayout(Ui);

	bool bMissing = false;
	const auto Value = [ViewTable, &bMissing, &OutError](const TCHAR* Name)
	{
		const FCatConstantRow* Row = ViewTable->FindRow<FCatConstantRow>(Name, TEXT("BattleArt"), false);
		if (!Row)
		{
			bMissing = true;
			OutError += FString::Printf(TEXT("DT_View 缺 %s；"), Name);
			return 0.0;
		}
		return Row->Value;
	};
	YScale = Value(TEXT("YScale"));
	Focal = Value(TEXT("Focal"));
	Center = FVector2D(Value(TEXT("CenterX")), Value(TEXT("CenterY")));
	ViewSize = FVector2D(Value(TEXT("ViewW")), Value(TEXT("ViewH")));
	CameraPos = FVector(Value(TEXT("CamX")), Value(TEXT("CamY")), Value(TEXT("CamZ")));
	PitchDegrees = Value(TEXT("Pitch"));
	FovDegrees = Value(TEXT("FovH"));
	TileCellY = Value(TEXT("TileCellY"));
	TileCell = FVector2D(Value(TEXT("TileCellW")), Value(TEXT("TileCellH")));
	CatCastleCorner = FVector2D(Value(TEXT("CatCastleCornerX")), Value(TEXT("CatCastleCornerY")));
	EnemyCastleCorner = FVector2D(Value(TEXT("EnemyCastleCornerX")), Value(TEXT("EnemyCastleCornerY")));
	SwayX = Value(TEXT("SwayX"));
	SwayY = Value(TEXT("SwayY"));
	IntroPush = Value(TEXT("IntroPush"));
	IntroSeconds = Value(TEXT("IntroSeconds"));
	return !bMissing;
}

const FArtLayer* FBattleArt::FindLayer(FName Id) const
{
	return Layers.FindByPredicate([Id](const FArtLayer& Layer) { return Layer.Id == Id; });
}

FVector FBattleArt::CameraForward() const
{
	const double Theta = FMath::DegreesToRadians(PitchDegrees);
	return FVector(FMath::Cos(Theta), 0.0, -FMath::Sin(Theta));
}

FVector FBattleArt::CameraUp() const
{
	const double Theta = FMath::DegreesToRadians(PitchDegrees);
	return FVector(FMath::Sin(Theta), 0.0, FMath::Cos(Theta));
}

FVector FBattleArt::FlatToWorld(const FVector2D& Flat) const
{
	return FVector(-Flat.Y * YScale, Flat.X, 0.0);
}

FVector2D FBattleArt::WorldToFlat(const FVector& World) const
{
	return FVector2D(World.Y, -World.X / YScale);
}

FVector FBattleArt::ScreenToWorld(const FVector2D& Canvas, double Depth) const
{
	const double Right = (Canvas.X - Center.X) / Focal * Depth;
	const double Up = (Center.Y - Canvas.Y) / Focal * Depth;
	return CameraPos + CameraForward() * Depth + CameraRight() * Right + CameraUp() * Up;
}

FVector FBattleArt::GroundFromCanvas(const FVector2D& Canvas) const
{
	const FVector Ray = CameraForward() * Focal + CameraRight() * (Canvas.X - Center.X) + CameraUp() * (Center.Y - Canvas.Y);
	return CameraPos + Ray * (-CameraPos.Z / Ray.Z);
}

double FBattleArt::DepthOf(const FVector& World) const
{
	return FVector::DotProduct(World - CameraPos, CameraForward());
}

FVector2D FBattleArt::FlatToScreen(const FVector2D& Flat) const
{
	const FVector Offset = FlatToWorld(Flat) - CameraPos;
	const double Depth = FVector::DotProduct(Offset, CameraForward());
	return FVector2D(
		Center.X + Focal * FVector::DotProduct(Offset, CameraRight()) / Depth,
		Center.Y - Focal * FVector::DotProduct(Offset, CameraUp()) / Depth);
}
