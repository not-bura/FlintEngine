#pragma once
#include "Domain/Std/Text.h"

#include "Assembly.h"
#include <string_view>

namespace FlintEngine::Script
{
    // Compiler-only names. Indices are the host's callback ABI.
    struct SceneField
    {
        FlintStd::string_view callback, name;
        si4 input, output;
        FlintStd::string_view type;
    };

    inline constexpr SceneField SceneFields[]{
        { "UpdateEntity", "entity.base.position.x", 0, -1, "float" },
        { "UpdateEntity", "entity.base.position.y", 1, -1, "float" },
        { "UpdateEntity", "entity.base.position.z", 2, -1, "float" },
        { "UpdateEntity", "entity.base.rotation.x", 3, -1, "float" },
        { "UpdateEntity", "entity.base.rotation.y", 4, -1, "float" },
        { "UpdateEntity", "entity.base.rotation.z", 5, -1, "float" },
        { "UpdateEntity", "entity.base.scale.x", 6, -1, "float" },
        { "UpdateEntity", "entity.base.scale.y", 7, -1, "float" },
        { "UpdateEntity", "entity.base.scale.z", 8, -1, "float" },
        { "UpdateEntity", "entity.index", 9, -1, "float" },
        { "UpdateEntity", "entity.count", 10, -1, "float" },
        { "UpdateEntity", "deltaTime", 11, -1, "float" },
        { "UpdateEntity", "entity.transform.position.x", 12, 0, "float" },
        { "UpdateEntity", "entity.transform.position.y", 13, 1, "float" },
        { "UpdateEntity", "entity.transform.position.z", 14, 2, "float" },
        { "UpdateEntity", "entity.transform.rotation.x", 15, 3, "float" },
        { "UpdateEntity", "entity.transform.rotation.y", 16, 4, "float" },
        { "UpdateEntity", "entity.transform.rotation.z", 17, 5, "float" },
        { "UpdateEntity", "entity.transform.scale.x", 18, 6, "float" },
        { "UpdateEntity", "entity.transform.scale.y", 19, 7, "float" },
        { "UpdateEntity", "entity.transform.scale.z", 20, 8, "float" },
        { "OnKey", "lighting.sun", 0, 0, "float" },
        { "OnKey", "lighting.points", 1, 1, "bool" },
        { "OnKey", "mesh.glass", 2, 2, "bool" },
        { "OnKey", "mesh.shading", 3, 3, "Shading" },
        { "OnKey", "mesh.texture", 4, 4, "Texture" },
        { "OnKey", "surface.toon", 5, 5, "bool" },
        { "OnKey", "surface.metallic", 6, 6, "float" },
        { "OnKey", "surface.roughness", 7, 7, "float" },
        { "OnKey", "surface.yaw", 8, 8, "float" },
        { "OnKey", "surface.selection", 9, 9, "Selection" },
        { "OnKey", "surface.compute", 10, 10, "bool" },
        { "OnKey", "surface.focus", 11, 11, "bool" },
        { "OnKey", "surface.ao", 12, 12, "bool" },
        { "OnKey", "surface.outline", 13, 13, "bool" },
        { "OnKey", "surface.fade", 14, 14, "bool" },
        { "OnKey", "surface.softboxes", 15, 15, "bool" },
        { "PointLight", "light.position.x", -1, 0, "float" },
        { "PointLight", "light.position.y", -1, 1, "float" },
        { "PointLight", "light.position.z", -1, 2, "float" },
        { "PointLight", "light.radius", -1, 3, "float" },
        { "PointLight", "light.color.r", -1, 4, "float" },
        { "PointLight", "light.color.g", -1, 5, "float" },
        { "PointLight", "light.color.b", -1, 6, "float" },
        { "PointLight", "light.intensity", -1, 7, "float" },
        { "TerrainTint", "color.r", -1, 0, "float" },
        { "TerrainTint", "color.g", -1, 1, "float" },
        { "TerrainTint", "color.b", -1, 2, "float" },
        { "TerrainTint", "sample.dx", 0, -1, "float" },
        { "TerrainTint", "sample.dz", 1, -1, "float" },
        { "FaceColor", "color.r", -1, 0, "float" },
        { "FaceColor", "color.g", -1, 1, "float" },
        { "FaceColor", "color.b", -1, 2, "float" },
        { "InstanceHeight", "sample.z", 0, -1, "float" },
        { "Height", "sample.z", 0, -1, "float" },
        { "Shade", "sample.z", 0, -1, "float" },
        { "Shade", "sample.level", 1, -1, "float" },
        { "TraceParameters", "target.position.x", 7, -1, "float" },
        { "TraceParameters", "target.position.y", 8, -1, "float" },
        { "TraceParameters", "target.position.z", 9, -1, "float" },
        { "TraceParameters", "target.scale.x", 10, -1, "float" },
        { "TraceParameters", "target.scale.y", 11, -1, "float" },
        { "TraceParameters", "target.scale.z", 12, -1, "float" },
    };
    struct SceneConstant
    {
        FlintStd::string_view type, name;
        ui4 value;
    };
    inline constexpr SceneConstant SceneConstants[]{
        { "Face", "Front", 0 },
        { "Face", "Back", 1 },
        { "Face", "Side", 2 },
        { "Face", "Cap", 3 },
        { "Primitive", "Torus", 0 },
        { "Primitive", "Tetrahedron", 1 },
        { "Primitive", "Cylinder", 2 },
        { "Palette", "Default", 0 },
        { "Palette", "Rectangle", 1 },
        { "Palette", "Triangle", 2 },
        { "Palette", "Circle", 3 },
        { "Band", "Default", 0 },
        { "Band", "Upper", 1 },
        { "Band", "Lower", 2 },
        { "Shading", "Unlit", 0 },
        { "Shading", "Lit", 1 },
        { "Shading", "PBR", 2 },
        { "Shading", "Toon", 3 },
        { "Texture", "None", 0 },
        { "Texture", "Nearest", 1 },
        { "Texture", "Linear", 2 },
        { "Selection", "All", 0 },
        { "Selection", "Torus", 1 },
        { "Selection", "Tetrahedron", 2 },
        { "Selection", "Cylinder", 3 },
        { "Digit", "D0", 0 },
        { "Digit", "D1", 1 },
        { "Digit", "D2", 2 },
        { "Digit", "D3", 3 },
        { "Digit", "D4", 4 },
        { "Digit", "D5", 5 },
        { "Digit", "D6", 6 },
        { "Digit", "D7", 7 },
        { "Digit", "D8", 8 },
        { "Digit", "D9", 9 },
        { "Key", "Period", 190 },
        { "Key", "Space", 32 },
        { "Key", "Shift", 16 },
        { "Key", "Left", 37 },
        { "Key", "Up", 38 },
        { "Key", "Right", 39 },
        { "Key", "Down", 40 }
    };
}
