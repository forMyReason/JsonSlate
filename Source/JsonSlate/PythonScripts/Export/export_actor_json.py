# 本脚本用于导出当前关卡中所有 StaticMeshActor 的世界 Transform 为 JSON

import os
import json
import sys
import unreal

OUTPUT_DIR = r"E:/UnrealProjects/L_UnrealExample/Saved/JsonSlate/ActorJsonExport/"
DEFAULT_FILENAME = "static_mesh_transforms.json"

def get_static_mesh_actors_transforms():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    static_mesh_actors = []
    for actor in actors:
        try:
            if actor is not None:
                static_mesh_actors.append(actor)
        except Exception:
            continue

    transform_data = []
    for actor in static_mesh_actors:
        transform = actor.get_actor_transform()
        transform_info = {
            "name": actor.get_actor_label(),
            "location": {
                "x": transform.translation.x,
                "y": transform.translation.y,
                "z": transform.translation.z,
            },
            "rotation": {
                "roll": transform.rotation.x,
                "pitch": transform.rotation.y,
                "yaw": transform.rotation.z,
            },
            "scale": {
                "x": transform.scale3d.x,
                "y": transform.scale3d.y,
                "z": transform.scale3d.z,
            },
        }
        transform_data.append(transform_info)

    return transform_data


def export_transforms_to_json(file_path):
    dir_name = os.path.dirname(os.path.abspath(file_path))
    if dir_name:
        os.makedirs(dir_name, exist_ok=True)

    transform_data = get_static_mesh_actors_transforms()
    with open(file_path, "w", encoding="utf-8") as json_file:
        json.dump(transform_data, json_file, indent=4, ensure_ascii=False)
    unreal.log(f"JsonSlate export_actor_json: Transform data exported to {file_path}")


def main():
    out_dir = OUTPUT_DIR
    if len(sys.argv) >= 2 and sys.argv[1].strip():
        out_dir = sys.argv[1].strip()
    if not out_dir.endswith("/") and not out_dir.endswith("\\"):
        out_dir += "/"
    file_path = os.path.join(out_dir, DEFAULT_FILENAME).replace("\\", "/")
    export_transforms_to_json(file_path)


main()
