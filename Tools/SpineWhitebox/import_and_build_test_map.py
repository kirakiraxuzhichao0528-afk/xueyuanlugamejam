# -*- coding: utf-8 -*-
"""在 UE 里导入白纸片 Spine 资源，并生成 S1 测试地图 /Game/Maps/PaperTest。

由 UE 的 Python 命令行运行（不要直接用系统 Python）：
  UnrealEditor-Cmd.exe <工程>.uproject -run=pythonscript -script="<本文件绝对路径>"
"""
import os

import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SOURCE_DIR = os.path.join(PROJECT_DIR, "Art", "Spine", "Whitebox")
DEST = "/Game/Spine/Whitebox"
MAP_PATH = "/Game/Maps/PaperTest"

# demo 里的属性颜色（火红、风绿、水蓝）；敌人用深色
FIRE = unreal.LinearColor(0.886, 0.294, 0.290, 1.0)
WIND = unreal.LinearColor(0.486, 0.702, 0.259, 1.0)
WATER = unreal.LinearColor(0.259, 0.647, 0.961, 1.0)
WATER_DARK = unreal.LinearColor(0.114, 0.373, 0.580, 1.0)
WHITE = unreal.LinearColor(1.0, 1.0, 1.0, 1.0)


def import_files(names, dest=DEST):
    tasks = []
    for name in names:
        task = unreal.AssetImportTask()
        task.filename = os.path.join(SOURCE_DIR, name)
        task.destination_path = dest
        task.automated = True
        task.replace_existing = True
        task.save = True
        if name.endswith(".png"):
            # 走老的贴图导入器：Interchange 导完会同步内容浏览器，命令行模式下会崩
            task.factory = unreal.TextureFactory()
        tasks.append(task)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    for task in tasks:
        unreal.log("import {} -> {}".format(task.filename, list(task.imported_object_paths)))


def spawn(cls, location, yaw=0.0):
    sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    return sub.spawn_actor_from_class(cls, location, unreal.Rotator(0.0, 0.0, yaw))


def main():
    # 贴图先单独导进 Textures/：Spine 图集导入器自己导贴图时会同步内容浏览器，
    # 命令行模式没有界面会崩；贴图已存在且没变时它就直接复用
    import_files(["paper.png"], DEST + "/Textures")
    import_files(["paper.atlas"])
    import_files(["cat.json", "spirit.json", "base.json"])

    atlas = unreal.load_asset(DEST + "/paper")
    cat = unreal.load_asset(DEST + "/cat")
    spirit = unreal.load_asset(DEST + "/spirit")
    base = unreal.load_asset(DEST + "/base")
    unreal.log("atlas={} cat={} spirit={} base={}".format(atlas, cat, spirit, base))

    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)

    unit_cls = unreal.load_class(None, "/Script/xueyuanlu.PaperUnitActor")
    row = [
        (cat, WHITE, -360.0),
        (cat, FIRE, -180.0),
        (cat, WIND, 0.0),
        (cat, WATER, 180.0),
        (spirit, WATER_DARK, 360.0),
        (base, WHITE, 560.0),
    ]
    for skel, tint, x in row:
        actor = spawn(unit_cls, unreal.Vector(x, 0.0, 0.0))
        actor.set_editor_property("atlas", atlas)
        actor.set_editor_property("skeleton_data", skel)
        actor.set_editor_property("tint", tint)

    # 相机在 +Y 一侧略高处，看向 -Y（Spine 网格法线朝 +Y）
    cam = spawn(unreal.CameraActor, unreal.Vector(100.0, 1100.0, 260.0), -90.0)
    cam.set_actor_rotation(unreal.Rotator(0.0, -8.0, -90.0), False)
    cam.set_editor_property("auto_activate_for_player", unreal.AutoReceiveInput.PLAYER0)

    floor = spawn(unreal.StaticMeshActor, unreal.Vector(100.0, 0.0, -2.0))
    floor.static_mesh_component.set_static_mesh(unreal.load_asset("/Engine/BasicShapes/Plane"))
    floor.set_actor_scale3d(unreal.Vector(16.0, 8.0, 1.0))

    spawn(unreal.DirectionalLight, unreal.Vector(0.0, 0.0, 600.0)).set_actor_rotation(
        unreal.Rotator(0.0, -50.0, -60.0), False)
    spawn(unreal.SkyLight, unreal.Vector(0.0, 0.0, 400.0))

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH)
    unreal.log("save map {} -> {}".format(MAP_PATH, ok))


main()
