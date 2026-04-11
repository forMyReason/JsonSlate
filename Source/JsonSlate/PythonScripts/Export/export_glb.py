# 导出当前选中的资产（内容浏览器）或关卡 Actor 为 .glb
#
# 行为说明（与 UE glTF Exporter 一致）：
# - 选中 StaticMesh / SkeletalMesh 资产：逐个导出为独立 GLB（selected_actors 传空集）。
# - 选中关卡中的 StaticMeshActor / SkeletalMeshActor：对每个 Actor 使用「当前编辑器 World + 仅含该 Actor 的集合」
#   导出，便于带关卡中的变换与实例信息（每个 Actor 一个 GLB）。
#
# 用法：
# 1. 在内容浏览器和/或视口中选中目标后，在 Python 中执行本脚本。
# 2. 可选：第一个命令行参数为输出目录（否则使用下方 OUTPUT_DIR）。
#
# 依赖：编辑器启用 glTF Exporter 插件（GLTFExporter）。
# 参考：https://dev.epicgames.com/documentation/en-us/unreal-engine/scripting-gltf-exports-in-unreal-engine

import unreal
import os
import re
import sys
import time

# 默认输出目录（可被 sys.argv[1] 覆盖）
OUTPUT_DIR = r"E:/UnrealProjects/L_UnrealExample/Saved/JsonSlate/GLB_Export/"


def _sanitize_filename(name):
    if not name:
        return "export"
    return re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", str(name).strip())[:200]


def _ensure_trailing_slash(path):
    path = path.replace("\\", "/")
    if not path.endswith("/"):
        path += "/"
    return path


def _get_editor_world():
    try:
        sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        return sub.get_editor_world()
    except Exception:
        try:
            return unreal.EditorLevelLibrary.get_editor_world()
        except Exception:
            return None


def _unique_output_path(output_dir, base_name, used):
    stem = _sanitize_filename(base_name)
    candidate = stem + ".glb"
    n = 1
    while candidate.lower() in used:
        candidate = f"{stem}_{n}.glb"
        n += 1
    used.add(candidate.lower())
    return os.path.join(output_dir, candidate).replace("\\", "/")


def export_selected_to_glb():
    output_dir = OUTPUT_DIR
    if len(sys.argv) >= 2 and sys.argv[1].strip():
        output_dir = sys.argv[1].strip()

    output_dir = _ensure_trailing_slash(os.path.abspath(output_dir))
    try:
        os.makedirs(output_dir, exist_ok=True)
    except OSError as e:
        unreal.log_error(f"JsonSlate export_glb: 无法创建输出目录 {output_dir}: {e}")
        return

    export_options = unreal.GLTFExportOptions()
    export_options.export_vertex_colors = True

    empty_actor_set = set()
    used_filenames = set()
    exported = 0
    t0 = time.perf_counter()

    # ----- 内容浏览器：选中的资产 -----
    try:
        selected_assets = unreal.EditorUtilityLibrary.get_selected_assets()
    except Exception as e:
        unreal.log_warning(f"JsonSlate export_glb: get_selected_assets 失败: {e}")
        selected_assets = []

    for asset in selected_assets:
        cls = asset.get_class()
        if not (
            unreal.MathLibrary.class_is_child_of(cls, unreal.StaticMesh)
            or unreal.MathLibrary.class_is_child_of(cls, unreal.SkeletalMesh)
        ):
            continue

        out_path = _unique_output_path(output_dir, asset.get_name(), used_filenames)
        try:
            unreal.GLTFExporter.export_to_gltf(asset, out_path, export_options, empty_actor_set)
            unreal.log(f"JsonSlate export_glb: 资产 -> {out_path}")
            exported += 1
        except Exception as e:
            unreal.log_error(f"JsonSlate export_glb: 导出资产失败 {asset.get_name()}: {e}")

    # ----- 关卡：选中的 Actor -----
    world = _get_editor_world()
    try:
        actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        selected_actors = actor_sub.get_selected_level_actors()
    except Exception as e:
        unreal.log_warning(f"JsonSlate export_glb: get_selected_level_actors 失败: {e}")
        selected_actors = []

    if world is None:
        unreal.log_warning("JsonSlate export_glb: 无法获取编辑器 World，跳过 Actor 导出。")
    else:
        for actor in selected_actors:
            if actor is None:
                continue
            acls = actor.get_class()
            if not (
                unreal.MathLibrary.class_is_child_of(acls, unreal.StaticMeshActor)
                or unreal.MathLibrary.class_is_child_of(acls, unreal.SkeletalMeshActor)
            ):
                continue

            one = set()
            one.add(actor)
            base = actor.get_actor_label() or actor.get_name()
            out_path = _unique_output_path(output_dir, base, used_filenames)
            try:
                unreal.GLTFExporter.export_to_gltf(world, out_path, export_options, one)
                unreal.log(f"JsonSlate export_glb: Actor -> {out_path}")
                exported += 1
            except Exception as e:
                unreal.log_error(f"JsonSlate export_glb: 导出 Actor 失败 {base}: {e}")

    dt = time.perf_counter() - t0
    if exported == 0:
        unreal.log_warning(
            "JsonSlate export_glb: 未导出任何文件。请在内容浏览器选中 StaticMesh/SkeletalMesh，"
            "或在关卡中选中 StaticMeshActor/SkeletalMeshActor；并确保已启用 glTF Exporter 插件。"
        )
    else:
        unreal.log(f"JsonSlate export_glb: 完成 {exported} 个 GLB，耗时 {dt:.2f}s，目录: {output_dir}")


export_selected_to_glb()
