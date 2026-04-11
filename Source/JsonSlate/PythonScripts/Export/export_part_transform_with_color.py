# 导出所有static mesh actor 的transform和材质base color到json文件中

import unreal
import json

def get_static_mesh_actors_transforms_with_color():
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
    static_mesh_actors = [actor for actor in actors if isinstance(actor, unreal.StaticMeshActor)]
    
    transform_data = []
    
    for actor in static_mesh_actors:
        transform = actor.get_actor_transform()
        static_mesh_actor = actor
        # 每个actor的BaseColor
        static_mesh_component = actor.get_component_by_class(unreal.StaticMeshComponent)
        if static_mesh_component:
            materials = static_mesh_component.get_materials()
            for material in materials:
                material_instance = unreal.load_asset(material.get_path_name())
                vector_params = unreal.MaterialEditingLibrary.get_vector_parameter_names(material_instance)
                if len(vector_params) > 0:
                    color_name = vector_params[0]
                    color = unreal.MaterialEditingLibrary.get_material_instance_vector_parameter_value(material_instance, color_name)
                else:
                    color = unreal.LinearColor(0, 0, 0, 1)
                    unreal.log_error(f"Material {material.get_name()} has no vector parameter")

        transform_info = {
            "name": actor.get_actor_label(),
            "location": {
                "x": transform.translation.x,
                "y": transform.translation.y,
                "z": transform.translation.z
            },
            "rotation": {
                "roll": transform.rotation.x,
                "pitch": transform.rotation.y,
                "yaw": transform.rotation.z
            },
            "scale": {
                "x": transform.scale3d.x,
                "y": transform.scale3d.y,
                "z": transform.scale3d.z
            },
            "color" : {
                "r": color.r,
                "g": color.g,
                "b": color.b,
                "a": color.a
            }
        }
        transform_data.append(transform_info)
    
    return transform_data

def export_SMActor_transforms_color_to_json(file_path):
    transform_data = get_static_mesh_actors_transforms_with_color()
    with open(file_path, 'w') as json_file:
        json.dump(transform_data, json_file, indent=4)
    print(f"Transform data exported to {file_path}")

# 调用示例，修改路径为合适的导出位置
export_SMActor_transforms_color_to_json("C:/Users/DELL/Desktop/227A9600-000-001_body_color.json")