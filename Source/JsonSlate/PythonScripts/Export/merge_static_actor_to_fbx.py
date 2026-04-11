# 将当前选中的资产（内容浏览器）或关卡 Actor 导出为 FBX
#
# - 资产：支持 StaticMesh、SkeletalMesh，使用 AssetExportTask + FBX 导出器
# - Actor：StaticMeshActor 先合并为临时 StaticMesh 再导出（保留实例化后的网格）；
#          SkeletalMeshActor 导出其 SkeletalMesh 资产（骨骼网格局部空间，与引擎 FBX 导出一致）
#
# 可选：第一个命令行参数为磁盘输出目录（否则使用 OUTPUT_DIR）
# 临时合并资产保存在 TEMP_PACKAGE_ROOT，导出后会尝试删除

import unreal
import os
import re
import sys
import time

OUTPUT_DIR = r"E:/UnrealProjects/L_UnrealExample/Saved/JsonSlate/FBX_Export/"
# 合并 StaticMeshActor 时使用的临时包路径（需唯一子名避免冲突）
TEMP_PACKAGE_ROOT = "/Game/Temp_JsonSlate_Fbx"


def _sanitize_filename(name):
    if not name:
        return "export"
    return re.sub(r'[<>:"/\\|?*\x00-\x1f]', "_", str(name).strip())[:180]


def _ensure_disk_dir(path):
    path = os.path.abspath(path)
    os.makedirs(path, exist_ok=True)
    return path.replace("\\", "/") + ("/" if not path.endswith(os.sep) else "")


def _actor_export_basename(actor):
    """用于磁盘文件名；避免空字符串（会导致 SetActorLabel / 合并失败）。"""
    if actor is None:
        return "export"
    try:
        lab = actor.get_actor_label()
        if lab and str(lab).strip():
            return str(lab).strip()
    except Exception:
        pass
    try:
        n = actor.get_name()
        if n and str(n).strip():
            return str(n).strip()
    except Exception:
        pass
    return "Actor"


def _get_static_mesh_from_component(smc):
    """UE Python 各版本对 StaticMeshComponent 取网格 API 不一致，做兼容。"""
    if smc is None:
        return None
    try:
        m = smc.get_static_mesh()
        if m:
            return m
    except Exception:
        pass
    try:
        m = smc.get_editor_property("static_mesh")
        if m:
            return m
    except Exception:
        pass
    try:
        m = smc.static_mesh
        if m:
            return m
    except Exception:
        pass
    return None


def _clear_level_selection():
    """合并出的临时 Actor 若仍被 TypedElement / 选中引用，直接 Destroy 易触发引擎 Fatal；先清空选中。"""
    try:
        unreal.get_editor_subsystem(unreal.EditorActorSubsystem).set_selected_level_actors([])
    except Exception:
        pass
    try:
        unreal.EditorLevelLibrary.set_selected_level_actors([])
    except Exception:
        pass


def _resolve_merged_static_mesh(pkg_base):
    """spawn_merged_actor=False 时，合并结果写入包；尝试解析 UStaticMesh 对象路径。"""
    if not pkg_base:
        return None
    pkg_base = pkg_base.replace("\\", "/").rstrip("/")
    short = pkg_base.rsplit("/", 1)[-1]
    for suffix in (short, "MergedMesh", "MergedStaticMesh", "StaticMesh"):
        try:
            p = f"{pkg_base}.{suffix}"
            a = unreal.load_asset(p)
            if a and unreal.MathLibrary.class_is_child_of(a.get_class(), unreal.StaticMesh):
                return a
        except Exception:
            continue
    try:
        parent = pkg_base.rsplit("/", 1)[0]
        assets = unreal.EditorAssetLibrary.list_assets(parent, recursive=False, include_folder=False)
        for ap in assets:
            if short not in ap and pkg_base not in ap:
                continue
            try:
                base = ap.split(".")[0]
                a = unreal.EditorAssetLibrary.load_asset(base)
                if a and unreal.MathLibrary.class_is_child_of(a.get_class(), unreal.StaticMesh):
                    return a
            except Exception:
                continue
    except Exception:
        pass
    return None


def _schedule_destroy_actor_and_delete_asset(merged_actor, mesh_path):
    """
    仍需要销毁关卡中的合并 Actor 时，放到下一 Slate Tick，并先清空选中，
    减轻 TypedElementFramework 在销毁时的外部引用崩溃。
    """
    done = [False]
    handle_ref = [None]

    def _on_tick(delta_time=0.0):
        if done[0]:
            return
        done[0] = True
        _clear_level_selection()
        try:
            if merged_actor is not None:
                merged_actor.destroy_actor()
        except Exception:
            pass
        if mesh_path:
            try:
                unreal.EditorAssetLibrary.delete_asset(mesh_path)
            except Exception:
                pass
        h = handle_ref[0]
        if h is not None:
            try:
                unreal.unregister_slate_pre_tick_callback(h)
            except Exception:
                pass

    try:
        handle_ref[0] = unreal.register_slate_pre_tick_callback(_on_tick)
    except Exception:
        _clear_level_selection()
        try:
            if merged_actor is not None:
                merged_actor.destroy_actor()
        except Exception:
            pass
        if mesh_path:
            try:
                unreal.EditorAssetLibrary.delete_asset(mesh_path)
            except Exception:
                pass


def _get_skeletal_mesh_from_component(skc):
    if skc is None:
        return None
    try:
        m = skc.get_skeletal_mesh_asset()
        if m:
            return m
    except Exception:
        pass
    try:
        m = skc.get_editor_property("skeletal_mesh")
        if m:
            return m
    except Exception:
        pass
    try:
        m = skc.skeletal_mesh
        if m:
            return m
    except Exception:
        pass
    return None


def _unique_disk_path(out_dir, base_name, used_lower):
    stem = _sanitize_filename(base_name)
    name = stem + ".fbx"
    i = 1
    while name.lower() in used_lower:
        name = f"{stem}_{i}.fbx"
        i += 1
    used_lower.add(name.lower())
    return os.path.join(out_dir, name).replace("\\", "/")


def export_selected_to_fbx():
    out_dir = OUTPUT_DIR
    if len(sys.argv) >= 2 and sys.argv[1].strip():
        out_dir = sys.argv[1].strip()
    try:
        out_dir = _ensure_disk_dir(out_dir)
    except OSError as e:
        unreal.log_error(f"JsonSlate FBX: 无法创建输出目录: {e}")
        return

    fbx_exporter_static = unreal.StaticMeshExporterFBX()
    fbx_option = unreal.FbxExportOption()

    try:
        fbx_exporter_skeletal = unreal.SkeletalMeshExporterFBX()
    except Exception:
        fbx_exporter_skeletal = None

    used_names = set()
    exported = 0
    t0 = time.perf_counter()

    static_mesh_sub = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    asset_sub = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
    actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    merge_setting = unreal.MeshMergingSettings()
    merge_setting.pivot_point_at_zero = True

    # ---------- 1) 内容浏览器选中资产 ----------
    try:
        selected_assets = unreal.EditorUtilityLibrary.get_selected_assets()
    except Exception as e:
        unreal.log_warning(f"JsonSlate FBX: get_selected_assets 失败: {e}")
        selected_assets = []

    for asset in selected_assets:
        if asset is None:
            continue
        cls = asset.get_class()
        path = _unique_disk_path(out_dir, asset.get_name(), used_names)

        if unreal.MathLibrary.class_is_child_of(cls, unreal.StaticMesh):
            try:
                task = unreal.AssetExportTask()
                task.object = asset
                task.filename = path
                task.exporter = fbx_exporter_static
                task.automated = True
                task.prompt = False
                task.options = fbx_option
                unreal.Exporter.run_asset_export_task(task)
                unreal.log(f"JsonSlate FBX: StaticMesh 资产 -> {path}")
                exported += 1
            except Exception as e:
                unreal.log_error(f"JsonSlate FBX: 导出 StaticMesh 失败 {asset.get_name()}: {e}")
            continue

        if unreal.MathLibrary.class_is_child_of(cls, unreal.SkeletalMesh):
            try:
                task = unreal.AssetExportTask()
                task.object = asset
                task.filename = path
                task.exporter = fbx_exporter_skeletal
                task.automated = True
                task.prompt = False
                task.options = fbx_option
                unreal.Exporter.run_asset_export_task(task)
                unreal.log(f"JsonSlate FBX: SkeletalMesh 资产 -> {path}")
                exported += 1
            except Exception as e:
                unreal.log_error(f"JsonSlate FBX: 导出 SkeletalMesh 失败 {asset.get_name()}: {e}")
            continue

    # ---------- 2) 关卡中选中的 Actor ----------
    try:
        selected_actors = actor_sub.get_selected_level_actors()
    except Exception as e:
        unreal.log_warning(f"JsonSlate FBX: get_selected_level_actors 失败: {e}")
        selected_actors = []

    # 确保临时根目录存在
    try:
        asset_sub.make_directory(TEMP_PACKAGE_ROOT)
    except Exception:
        pass

    merge_idx = [0]

    for actor in selected_actors:
        if actor is None:
            continue
        acls = actor.get_class()

        # StaticMeshActor：合并为临时 UStaticMesh 再导出。
        # 优先 spawn_merged_actor=False（只在内容中生成网格，关卡无临时 Actor），避免 TypedElement 销毁 Actor 时 Fatal。
        if unreal.MathLibrary.class_is_child_of(acls, unreal.StaticMeshActor):
            merge_idx[0] += 1
            base_name = _actor_export_basename(actor)
            pkg_base = f"{TEMP_PACKAGE_ROOT.rstrip('/')}/JSFBX_{merge_idx[0]}_{_sanitize_filename(actor.get_name())}"

            mesh = None
            merged_actor = None

            merge_options = unreal.MergeStaticMeshActorsOptions(
                destroy_source_actors=False,
                spawn_merged_actor=False,
                mesh_merging_settings=merge_setting,
            )
            merge_options.base_package_name = pkg_base
            try:
                merge_options.new_actor_label = f"JSFBX_Temp_{merge_idx[0]}_{_sanitize_filename(base_name)}"
            except Exception:
                pass

            try:
                merged_result = static_mesh_sub.merge_static_mesh_actors([actor], merge_options)
            except Exception as e:
                unreal.log_error(f"JsonSlate FBX: merge_static_mesh_actors 失败 {actor.get_name()}: {e}")
                continue

            if merged_result is not None:
                rcls = merged_result.get_class()
                if unreal.MathLibrary.class_is_child_of(rcls, unreal.StaticMesh):
                    mesh = merged_result
                elif unreal.MathLibrary.class_is_child_of(rcls, unreal.StaticMeshActor):
                    smc = merged_result.get_component_by_class(unreal.StaticMeshComponent)
                    mesh = _get_static_mesh_from_component(smc)
                    merged_actor = merged_result

            if mesh is None:
                try:
                    unreal.EditorAssetLibrary.save_directory(TEMP_PACKAGE_ROOT)
                except Exception:
                    pass
                mesh = _resolve_merged_static_mesh(pkg_base)

            if mesh is None:
                unreal.log_warning(
                    f"JsonSlate FBX: spawn=False 未得到网格，改用 spawn=True 并延迟清理 Actor（{actor.get_name()}）"
                )
                merge_options.spawn_merged_actor = True
                try:
                    merged_actor = static_mesh_sub.merge_static_mesh_actors([actor], merge_options)
                except Exception as e:
                    unreal.log_error(f"JsonSlate FBX: merge(spawn=True) 失败 {actor.get_name()}: {e}")
                    continue
                if merged_actor is None:
                    unreal.log_warning(f"JsonSlate FBX: 合并未返回 Actor，跳过 {actor.get_name()}")
                    continue
                smc = merged_actor.get_component_by_class(unreal.StaticMeshComponent)
                mesh = _get_static_mesh_from_component(smc)

            if mesh is None:
                unreal.log_warning(f"JsonSlate FBX: 合并结果无 StaticMesh，跳过 {actor.get_name()}")
                if merged_actor is not None:
                    _schedule_destroy_actor_and_delete_asset(merged_actor, "")
                continue

            mesh_path = mesh.get_path_name()
            disk_path = _unique_disk_path(out_dir, base_name, used_names)
            try:
                task = unreal.AssetExportTask()
                task.object = mesh
                task.filename = disk_path
                task.exporter = fbx_exporter_static
                task.automated = True
                task.prompt = False
                task.options = fbx_option
                unreal.Exporter.run_asset_export_task(task)
                unreal.log(f"JsonSlate FBX: StaticMeshActor -> {disk_path}")
                exported += 1
            except Exception as e:
                unreal.log_error(f"JsonSlate FBX: 写出 FBX 失败 {actor.get_name()}: {e}")

            if merged_actor is None:
                try:
                    unreal.EditorAssetLibrary.delete_asset(mesh_path)
                except Exception:
                    pass
            else:
                _schedule_destroy_actor_and_delete_asset(merged_actor, mesh_path)
            continue

        # SkeletalMeshActor：直接导出骨骼网格资产
        if unreal.MathLibrary.class_is_child_of(acls, unreal.SkeletalMeshActor):
            skc = actor.get_component_by_class(unreal.SkeletalMeshComponent)
            sk = _get_skeletal_mesh_from_component(skc)
            if sk is None:
                unreal.log_warning(f"JsonSlate FBX: SkeletalMeshActor 无网格 {actor.get_name()}")
                continue
            disk_path = _unique_disk_path(out_dir, _actor_export_basename(actor), used_names)
            try:
                task = unreal.AssetExportTask()
                task.object = sk
                task.filename = disk_path
                task.exporter = fbx_exporter_skeletal if fbx_exporter_skeletal else None
                task.automated = True
                task.prompt = False
                task.options = fbx_option
                unreal.Exporter.run_asset_export_task(task)
                unreal.log(f"JsonSlate FBX: SkeletalMeshActor -> {disk_path}")
                exported += 1
            except Exception as e:
                unreal.log_error(f"JsonSlate FBX: 导出 SkeletalMeshActor 失败 {actor.get_name()}: {e}")

    dt = time.perf_counter() - t0
    if exported == 0:
        unreal.log_warning(
            "JsonSlate FBX: 未导出任何文件。请在内容浏览器选中 StaticMesh/SkeletalMesh，"
            "或在关卡中选中 StaticMeshActor/SkeletalMeshActor。"
        )
    else:
        unreal.log(f"JsonSlate FBX: 完成 {exported} 个 FBX，耗时 {dt:.2f}s，目录: {out_dir}")


export_selected_to_fbx()
