#pragma once
#include "SceneView.h"
#include "Application/Scene/SceneProgram.h"
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/StreamingScene.h"

namespace FlintEngine::Presentation
{
    class TerrainPass
    {
        RenderContext& m_context;
        Runtime::SceneProgram::Curve m_x, m_y, m_z, m_pitch;
        sf4 m_far;

    public:
        StreamingScene scene;
        TerrainPass(RenderContext& context, const Runtime::SceneProgram& program);
        void Draw(Renderer3D& draw, Camera3D& camera, bool manual, sf4 distance, const SceneView& project);
    };
}
