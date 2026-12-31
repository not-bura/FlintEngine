#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Player.h"
#include "PlayerScene.h"
#include "PlayerShaders.h"
#include <cstring>
#include <source_location>
#include <d3d11.h>
#include <wrl/client.h>

namespace FlintEngine
{
    using Microsoft::WRL::ComPtr;
    using namespace Presentation;

    namespace
    {
        void Check(HRESULT value, FlintStd::source_location location = FlintStd::source_location::current())
        {
            if (FAILED(value))
            {
                throw FlintStd::runtime_error(("Direct3D 11 error " + FlintStd::to_string(value) +
                                         " at line " + FlintStd::to_string(location.line())).c_str());
            }
        }

        struct Pipeline
        {
            ComPtr<ID3D11InputLayout> layout;
            ComPtr<ID3D11VertexShader> vertex;
            ComPtr<ID3D11PixelShader> pixel;
            ComPtr<ID3D11DepthStencilState> depth;

            void Create(ID3D11Device* device, Span<const ui1> vs, Span<const ui1> ps, bool mesh)
            {
                Check(device->CreateVertexShader(vs.data(), vs.size(), nullptr, &vertex));
                Check(device->CreatePixelShader(ps.data(), ps.size(), nullptr, &pixel));
                const D3D11_INPUT_ELEMENT_DESC _inputs[]{
                    { "TEXCOORD", 0, mesh ? DXGI_FORMAT_R32G32B32_FLOAT : DXGI_FORMAT_R32G32_FLOAT, 0, 0,
                      D3D11_INPUT_PER_VERTEX_DATA, 0 },
                    { "TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(BatchVertex, color),
                      D3D11_INPUT_PER_VERTEX_DATA, 0 }
                };
                Check(device->CreateInputLayout(_inputs, 2, vs.data(), vs.size(), &layout));
                D3D11_DEPTH_STENCIL_DESC _depth{};
                _depth.DepthEnable = mesh;
                _depth.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                _depth.DepthFunc = D3D11_COMPARISON_LESS;
                Check(device->CreateDepthStencilState(&_depth, &depth));
            }
        };

        class DirectPlayer
        {
            ComPtr<ID3D11Device> m_device;
            ComPtr<ID3D11DeviceContext> m_context;
            ComPtr<IDXGISwapChain> m_chain;
            ComPtr<ID3D11RenderTargetView> m_color;
            ComPtr<ID3D11DepthStencilView> m_depth;
            ComPtr<ID3D11Buffer> m_vertices, m_params;
            Pipeline m_flat, m_mesh;
            si4 m_width = 0, m_height = 0;
            size m_capacity = 0;

            void Resize(si4 width, si4 height)
            {
                m_context->OMSetRenderTargets(0, nullptr, nullptr);
                m_color.Reset();
                m_depth.Reset();
                Check(m_chain->ResizeBuffers(0, width, height, DXGI_FORMAT_UNKNOWN, 0));
                ComPtr<ID3D11Texture2D> _image;
                Check(m_chain->GetBuffer(0, IID_PPV_ARGS(&_image)));
                Check(m_device->CreateRenderTargetView(_image.Get(), nullptr, &m_color));
                D3D11_TEXTURE2D_DESC _desc{};
                _desc.Width = width;
                _desc.Height = height;
                _desc.ArraySize = _desc.MipLevels = _desc.SampleDesc.Count = 1;
                _desc.Format = DXGI_FORMAT_D32_FLOAT;
                _desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
                ComPtr<ID3D11Texture2D> _depth;
                Check(m_device->CreateTexture2D(&_desc, nullptr, &_depth));
                Check(m_device->CreateDepthStencilView(_depth.Get(), nullptr, &m_depth));
                const D3D11_VIEWPORT _viewport{ 0, 0, float(width), float(height), 0, 1 };
                m_context->RSSetViewports(1, &_viewport);
                m_width = width;
                m_height = height;
            }

            void Draw(const Pipeline& pipeline, const PlayerBatch& batch)
            {
                if (batch.vertices.empty())
                {
                    return;
                }
                const auto _bytes = batch.vertices.size() * sizeof(BatchVertex);
                if (_bytes > m_capacity)
                {
                    if (_bytes > UINT_MAX)
                    {
                        throw FlintStd::runtime_error("Vertex batch too large");
                    }
                    D3D11_BUFFER_DESC _desc{};
                    _desc.ByteWidth = static_cast<UINT>(_bytes);
                    _desc.Usage = D3D11_USAGE_DYNAMIC;
                    _desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                    _desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
                    Check(m_device->CreateBuffer(&_desc, nullptr, m_vertices.ReleaseAndGetAddressOf()));
                    m_capacity = _bytes;
                }
                D3D11_MAPPED_SUBRESOURCE _mapped{};
                Check(m_context->Map(m_vertices.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &_mapped));
                FlintStd::memcpy(_mapped.pData, batch.vertices.data(), _bytes);
                m_context->Unmap(m_vertices.Get(), 0);
                const UINT _stride = sizeof(BatchVertex), _offset = 0;
                m_context->IASetInputLayout(pipeline.layout.Get());
                m_context->IASetVertexBuffers(0, 1, m_vertices.GetAddressOf(), &_stride, &_offset);
                m_context->UpdateSubresource(m_params.Get(), 0, nullptr, batch.parameters.data(), 0, 0);
                m_context->VSSetConstantBuffers(0, 1, m_params.GetAddressOf());
                m_context->VSSetShader(pipeline.vertex.Get(), nullptr, 0);
                m_context->PSSetShader(pipeline.pixel.Get(), nullptr, 0);
                m_context->OMSetDepthStencilState(pipeline.depth.Get(), 0);
                m_context->Draw(static_cast<UINT>(batch.vertices.size()), 0);
            }

        public:
            explicit DirectPlayer(HWND handle)
            {
                DXGI_SWAP_CHAIN_DESC _desc{};
                _desc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                _desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                _desc.BufferCount = 2;
                _desc.OutputWindow = handle;
                _desc.SampleDesc.Count = 1;
                _desc.Windowed = TRUE;
                _desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
                const D3D_FEATURE_LEVEL _level = D3D_FEATURE_LEVEL_11_0;
                const auto _create = [&](D3D_DRIVER_TYPE type)
                {
                    return D3D11CreateDeviceAndSwapChain(nullptr, type, nullptr, 0, &_level, 1, D3D11_SDK_VERSION,
                                                         &_desc, &m_chain, &m_device, nullptr, &m_context);
                };
                if (FAILED(_create(D3D_DRIVER_TYPE_HARDWARE)))
                {
                    Check(_create(D3D_DRIVER_TYPE_WARP));
                }
                m_flat.Create(m_device.Get(), FlatVertex, FlatFragment, false);
                m_mesh.Create(m_device.Get(), MeshVertex, MeshFragment, true);
                D3D11_BUFFER_DESC _constant{};
                _constant.ByteWidth = 16;
                _constant.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                Check(m_device->CreateBuffer(&_constant, nullptr, &m_params));
                D3D11_RASTERIZER_DESC _raster{};
                _raster.FillMode = D3D11_FILL_SOLID;
                _raster.CullMode = D3D11_CULL_NONE;
                _raster.DepthClipEnable = TRUE;
                ComPtr<ID3D11RasterizerState> _state;
                Check(m_device->CreateRasterizerState(&_raster, &_state));
                m_context->RSSetState(_state.Get());
                m_context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            }

            void Present(const PlayerFrame& frame, si4 width, si4 height)
            {
                if (width != m_width || height != m_height)
                {
                    Resize(width, height);
                }
                m_context->OMSetRenderTargets(1, m_color.GetAddressOf(), m_depth.Get());
                const sf4 _clear[]{ 0.06f, 0.08f, frame.blue, 1 };
                m_context->ClearRenderTargetView(m_color.Get(), _clear);
                m_context->ClearDepthStencilView(m_depth.Get(), D3D11_CLEAR_DEPTH, 1, 0);
                Draw(m_flat, frame.flat);
                Draw(m_mesh, frame.mesh);
                Check(m_chain->Present(1, 0));
            }
        };
    }

    PlayerRenderer CreatePlayerRenderer(HWND handle)
    {
        return [_player = FlintStd::make_shared<DirectPlayer>(handle)](const PlayerFrame& frame, si4 width, si4 height)
        {
            _player->Present(frame, width, height);
        };
    }
}
