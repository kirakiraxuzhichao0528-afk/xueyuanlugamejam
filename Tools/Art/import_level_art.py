# UE Python：把 Art/Level、Art/UI、Art/Units、Art/Story 的 png 导入成贴图，建分层材质 M_Layer、单位材质 M_Unit 和战斗地图。
# 用法：UnrealEditor-Cmd.exe xueyuanlu.uproject -run=pythonscript -script=Tools/Art/import_level_art.py
# 先跑 Tools/Art/extract_level_art.py、extract_ui_art.py、extract_char_art.py、extract_story_art.py 生成图。

import glob
import os

import unreal

DEST = "/Game/Art/Level"
MATERIAL = DEST + "/M_Layer"
MAP = "/Game/Maps/Battle"

project_dir = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
source_dir = os.path.join(project_dir, "Art", "Level")
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary

# 走老的贴图导入器：Interchange 导完要同步内容浏览器，命令行没有界面会崩。
tasks = []
UNIT_DEST = "/Game/Art/Units"
STORY_DEST = "/Game/Art/Story"
sources = [(source_dir, DEST), (os.path.join(project_dir, "Art", "UI"), "/Game/Art/UI"), (os.path.join(project_dir, "Art", "Units"), UNIT_DEST), (os.path.join(project_dir, "Art", "Story"), STORY_DEST)]
for folder, dest in sources:
  for path in sorted(glob.glob(os.path.join(folder, "*.png"))):
    name = os.path.splitext(os.path.basename(path))[0]
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = dest
    task.destination_name = "T_" + name
    task.automated = True
    task.replace_existing = True
    task.save = False
    task.factory = unreal.TextureFactory()
    tasks.append(task)
tools.import_asset_tasks(tasks)

count = 0
for task in tasks:
    texture = lib.load_asset(task.destination_path + "/" + task.destination_name)
    texture.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)
    # 单位图要缩到原来的三分之一左右显示、剧情图也要缩小显示，不做多级纹理会闪边；场景和界面基本按原大小显示
    shrunk = task.destination_path in (UNIT_DEST, STORY_DEST)
    texture.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE if shrunk else unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    texture.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    texture.set_editor_property("never_stream", True)
    texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
    texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
    lib.save_loaded_asset(texture)
    count += 1
unreal.log("[import_level_art] textures {}".format(count))


# 分层材质：不受光、半透明，贴图乘颜色。所有场景层、地形块、高亮都用它。
if lib.does_asset_exist(MATERIAL):
    lib.delete_asset(MATERIAL)
material = tools.create_asset("M_Layer", DEST, unreal.Material, unreal.MaterialFactoryNew())
material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided", True)
material.set_editor_property("disable_depth_test", True)
mel = unreal.MaterialEditingLibrary
sample = mel.create_material_expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -500, 0)
sample.set_editor_property("parameter_name", "Tex")
sample.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
tint = mel.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -500, 300)
tint.set_editor_property("parameter_name", "Tint")
tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
rgb = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 0)
mel.connect_material_expressions(sample, "RGB", rgb, "A")
mel.connect_material_expressions(tint, "", rgb, "B")
alpha = mel.create_material_expression(material, unreal.MaterialExpressionMultiply, -200, 300)
mel.connect_material_expressions(sample, "A", alpha, "A")
mel.connect_material_expressions(tint, "A", alpha, "B")
mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY)
mel.recompile_material(material)
lib.save_loaded_asset(material)
unreal.log("[import_level_art] material ok")

# 单位材质：在分层材质的基础上加闪白、描边和摆动。参数：
#   Tex 贴图；Tint 乘色（透明度用来淡出）；Flash 0~1 往白色靠；
#   Outline 描边颜色，透明度为 0 时不描；OutlineUV 描边宽度（贴图 UV）；
#   Sway 摆动方向乘幅度（世界单位）加相位；SwaySpeed 每秒弧度。图的上半部摆得多，脚底不动。
UNIT_MATERIAL = UNIT_DEST + "/M_Unit"
if lib.does_asset_exist(UNIT_MATERIAL):
    lib.delete_asset(UNIT_MATERIAL)
unit = tools.create_asset("M_Unit", UNIT_DEST, unreal.Material, unreal.MaterialFactoryNew())
unit.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
unit.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
unit.set_editor_property("two_sided", True)
unit.set_editor_property("disable_depth_test", True)


def param(cls, name, x, y, value):
    node = mel.create_material_expression(unit, cls, x, y)
    node.set_editor_property("parameter_name", name)
    node.set_editor_property("default_value", value)
    return node


def custom(code, output, inputs, x, y):
    node = mel.create_material_expression(unit, unreal.MaterialExpressionCustom, x, y)
    node.set_editor_property("code", code)
    node.set_editor_property("output_type", output)
    pins = []
    for name, *_ in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        pins.append(pin)
    node.set_editor_property("inputs", pins)
    # 向量参数默认那个输出只有 RGB，要带透明度得接 RGBA 输出
    for name, source, *pin in inputs:
        mel.connect_material_expressions(source, pin[0] if pin else "", node, name)
    return node


tex = mel.create_material_expression(unit, unreal.MaterialExpressionTextureObjectParameter, -900, 0)
tex.set_editor_property("parameter_name", "Tex")
tex.set_editor_property("texture", unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture"))
uv = mel.create_material_expression(unit, unreal.MaterialExpressionTextureCoordinate, -900, 200)
unit_tint = param(unreal.MaterialExpressionVectorParameter, "Tint", -900, 300, unreal.LinearColor(1, 1, 1, 1))
flash = param(unreal.MaterialExpressionScalarParameter, "Flash", -900, 450, 0.0)
outline = param(unreal.MaterialExpressionVectorParameter, "Outline", -900, 550, unreal.LinearColor(0, 0, 0, 0))
outline_uv = param(unreal.MaterialExpressionVectorParameter, "OutlineUV", -900, 700, unreal.LinearColor(0, 0, 0, 0))
color = custom("""
float4 Base = Texture2DSample(Tex, TexSampler, UV);
float Around = 0;
if (Outline.a > 0)
{
    [unroll] for (int i = 0; i < 12; i++)
    {
        float Angle = i * 0.5235988;
        Around = max(Around, Texture2DSample(Tex, TexSampler, UV + float2(cos(Angle), sin(Angle)) * OutlineUV.xy).a);
    }
}
float Edge = saturate(Around * Outline.a) * (1 - Base.a);
float3 Rgb = lerp(Base.rgb, float3(1, 1, 1), Flash) * Base.a + Outline.rgb * Edge;
float A = Base.a + Edge;
Rgb = A > 0.0001 ? Rgb / A : float3(0, 0, 0);
return float4(Rgb * Tint.rgb, A * Tint.a);
""", unreal.CustomMaterialOutputType.CMOT_FLOAT4,
    [("Tex", tex), ("UV", uv), ("Tint", unit_tint, "RGBA"), ("Flash", flash), ("Outline", outline, "RGBA"), ("OutlineUV", outline_uv, "RGBA")], -500, 0)
rgb_mask = mel.create_material_expression(unit, unreal.MaterialExpressionComponentMask, -200, 0)
# 遮罩的四个通道都写明：默认值不一定全关
for channel in ("r", "g", "b", "a"):
    rgb_mask.set_editor_property(channel, channel != "a")
mel.connect_material_expressions(color, "", rgb_mask, "")
alpha_mask = mel.create_material_expression(unit, unreal.MaterialExpressionComponentMask, -200, 200)
for channel in ("r", "g", "b", "a"):
    alpha_mask.set_editor_property(channel, channel == "a")
mel.connect_material_expressions(color, "", alpha_mask, "")
mel.connect_material_property(rgb_mask, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.connect_material_property(alpha_mask, "", unreal.MaterialProperty.MP_OPACITY)

time = mel.create_material_expression(unit, unreal.MaterialExpressionTime, -900, 900)
sway = param(unreal.MaterialExpressionVectorParameter, "Sway", -900, 1000, unreal.LinearColor(0, 0, 0, 0))
sway_speed = param(unreal.MaterialExpressionScalarParameter, "SwaySpeed", -900, 1150, 2.0)
offset = custom("""
float Up = saturate(1 - UV.y);
return Sway.xyz * sin(Time * SwaySpeed + Sway.w) * Up * Up;
""", unreal.CustomMaterialOutputType.CMOT_FLOAT3, [("UV", uv), ("Time", time), ("Sway", sway, "RGBA"), ("SwaySpeed", sway_speed)], -500, 900)
mel.connect_material_property(offset, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
mel.recompile_material(unit)
lib.save_loaded_asset(unit)
unreal.log("[import_level_art] unit material ok")

# 空地图：场景全由 ABattleView 在运行时搭。
unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ok = unreal.EditorLoadingAndSavingUtils.save_map(world, MAP)
unreal.log("[import_level_art] map ok={}".format(ok))
