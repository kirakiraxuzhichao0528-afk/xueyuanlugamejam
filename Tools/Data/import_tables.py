# UE Python：把 Data/*.csv 导入成 /Game/Data/DT_*。
# 用法：UnrealEditor-Cmd.exe xueyuanlu.uproject -run=pythonscript -script=Tools/Data/import_tables.py
# 改了 CSV 就重跑；改了 BattleRows.h 的字段要先编译。

import os

import unreal

DEST = "/Game/Data"
TABLES = {
    "Units": "CatUnitRow",
    "Elements": "CatElementRow",
    "Terrains": "CatTerrainRow",
    "BaseTiers": "CatBaseTierRow",
    "Bosses": "CatBossRow",
    "Constants": "CatConstantRow",
    "Levels": "CatLevelRow",
    "ArtLayers": "CatArtLayerRow",
    "Boards": "CatBoardRow",
    "View": "CatConstantRow",
    "Tree": "CatTreeRow",
    "MapNodes": "CatMapNodeRow",
    "MapCells": "CatMapCellRow",
    "MapEdges": "CatMapEdgeRow",
    "Story": "CatStoryRow",
    "UiLayout": "CatUiRow",
    "Castles": "CatCastleRow",
}

data_dir = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Data")
tools = unreal.AssetToolsHelpers.get_asset_tools()
failed = []

for name, struct_name in TABLES.items():
    struct = unreal.load_object(None, "/Script/xueyuanlu." + struct_name)
    asset_name = "DT_" + name
    asset_path = DEST + "/" + asset_name
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        table = unreal.EditorAssetLibrary.load_asset(asset_path)
    else:
        factory = unreal.DataTableFactory()
        factory.set_editor_property("struct", struct)
        table = tools.create_asset(asset_name, DEST, unreal.DataTable, factory)
    csv_path = os.path.join(data_dir, name + ".csv")
    ok = unreal.DataTableFunctionLibrary.fill_data_table_from_csv_file(table, csv_path, struct)
    rows = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
    unreal.log("[import_tables] {} ok={} rows={}".format(asset_name, ok, len(rows)))
    if not ok or not rows:
        failed.append(asset_name)
    unreal.EditorAssetLibrary.save_loaded_asset(table)

if failed:
    unreal.log_error("[import_tables] failed: " + ", ".join(failed))
else:
    unreal.log("[import_tables] all ok")
