# 背景音乐：Art/Audio/BgmMeta.mp3（局外，策划给的「局外.mp3」）、BgmBattle.mp3（局内，「局内.mp3」），导成循环的 SoundWave（2026-11-11 换成新音乐）
import os, unreal
d=unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
tasks=[]
for n in ("BgmMeta","BgmBattle"):
    t=unreal.AssetImportTask(); t.filename=os.path.join(d,"Art","Audio",n+".mp3"); t.destination_path="/Game/Art/Audio"; t.destination_name="S_"+n
    t.automated=True; t.replace_existing=True; t.save=True; tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for n in ("BgmMeta","BgmBattle"):
    a=unreal.EditorAssetLibrary.load_asset("/Game/Art/Audio/S_"+n)
    unreal.log("[audio] {} {}".format(n, a))
    if a:
        a.set_editor_property("looping", True)
        unreal.EditorAssetLibrary.save_loaded_asset(a)
