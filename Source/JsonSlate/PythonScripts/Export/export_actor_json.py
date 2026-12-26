# 本脚本用于导出当前关卡中所有 StaticMeshActor 的世界 Transform 为 JSON

import os
import json
import sys
import unreal

OUTPUT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "JsonSlate", "ActorJsonExport")
DEFAULT_FILENAME = "static_mesh_transforms.json"

# 分帧等待（模拟高耗时），用 Tick 累计真实时间，不用 time.sleep。
BLOCK_SECONDS = 5.0
BLOCK_STEP_SECONDS = 1.0

# 每帧最多处理多少个 StaticMeshActor，避免导出阶段单帧过重。
ACTORS_PER_TICK = 40
USE_DEFERRED_EXPORT = True

_LOG_LABEL = "JsonSlate export_actor_json"


def _bootstrap_scripts_path():
    marker = "JsonSlate/PythonScripts"
    for entry in sys.path:
        if marker in entry.replace("\\", "/"):
            return True

    candidates = []
    try:
        for plugin in unreal.PluginManager.get_discovered_plugins():
            name = plugin.get_name()
            if name and name.lower() == "jsonslate":
                candidates.append(
                    os.path.join(plugin.get_base_dir(), "Source", "JsonSlate", "PythonScripts")
                )
    except Exception:
        pass

    try:
        candidates.append(
            os.path.join(
                unreal.Paths.project_plugins_dir(),
                "JsonSlate",
                "Source",
                "JsonSlate",
                "PythonScripts",
            )
        )
    except Exception:
        pass

    for scripts_dir in candidates:
        scripts_dir = os.path.normpath(scripts_dir)
        if os.path.isdir(scripts_dir) and scripts_dir not in sys.path:
            sys.path.insert(0, scripts_dir)
            return True
    unreal.log_error(f"{_LOG_LABEL}: 无法定位 PythonScripts，候选: {candidates}")
    return False


def _import_deferred():
    import importlib

    try:
        return importlib.import_module("jsonslate_deferred")
    except ImportError:
        if not _bootstrap_scripts_path():
            raise
        return importlib.import_module("jsonslate_deferred")


def _actor_to_transform_info(actor):
    transform = actor.get_actor_transform()
    rotation = transform.rotation.rotator()
    return {
        "name": actor.get_actor_label(),
        "location": {
            "x": transform.translation.x,
            "y": transform.translation.y,
            "z": transform.translation.z,
        },
        "rotation": {
            "roll": rotation.roll,
            "pitch": rotation.pitch,
            "yaw": rotation.yaw,
        },
        "scale": {
            "x": transform.scale3d.x,
            "y": transform.scale3d.y,
            "z": transform.scale3d.z,
        },
    }


def get_static_mesh_actors_transforms():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    static_mesh_actors = []
    for actor in actors:
        if isinstance(actor, unreal.StaticMeshActor):
            static_mesh_actors.append(actor)

    transform_data = []
    for actor in static_mesh_actors:
        transform_data.append(_actor_to_transform_info(actor))

    return transform_data


def _write_transforms(file_path, transform_data):
    dir_name = os.path.dirname(os.path.abspath(file_path))
    if dir_name:
        os.makedirs(dir_name, exist_ok=True)
    with open(file_path, "w", encoding="utf-8") as json_file:
        json.dump(transform_data, json_file, indent=4, ensure_ascii=False)
    unreal.log(f"{_LOG_LABEL}: Transform data exported to {file_path}")


def export_transforms_to_json_sync(file_path):
    transform_data = get_static_mesh_actors_transforms()
    _write_transforms(file_path, transform_data)


def export_transforms_to_json_deferred(file_path):
    deferred = _import_deferred()
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    static_mesh_actors = [a for a in actors if isinstance(a, unreal.StaticMeshActor)]

    def _on_batched(transform_data):
        _write_transforms(file_path, transform_data)

    deferred.run_batched(
        static_mesh_actors,
        _actor_to_transform_info,
        _on_batched,
        items_per_tick=ACTORS_PER_TICK,
        label=_LOG_LABEL,
    )


def export_transforms_to_json(file_path):
    if USE_DEFERRED_EXPORT:
        export_transforms_to_json_deferred(file_path)
    else:
        export_transforms_to_json_sync(file_path)


def _resolve_output_path():
    out_dir = OUTPUT_DIR
    if len(sys.argv) >= 2 and sys.argv[1].strip():
        out_dir = sys.argv[1].strip()
    if not out_dir.endswith("/") and not out_dir.endswith("\\"):
        out_dir += "/"
    return os.path.join(out_dir, DEFAULT_FILENAME).replace("\\", "/")


def _run_export_flow(file_path):
    if BLOCK_SECONDS > 0:
        deferred = _import_deferred()
        deferred.run_after_elapsed(
            BLOCK_SECONDS,
            lambda: export_transforms_to_json(file_path),
            label=_LOG_LABEL,
            progress_interval=BLOCK_STEP_SECONDS,
        )
    else:
        export_transforms_to_json(file_path)


def main():
    file_path = _resolve_output_path()
    _run_export_flow(file_path)


main()