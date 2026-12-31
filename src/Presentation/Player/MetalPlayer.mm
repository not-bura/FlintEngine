#include "Application/Scene/SceneSerializer.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Time.h"

#import <Cocoa/Cocoa.h>
#import <MetalKit/MetalKit.h>
#include "PlayerScene.h"
#include <fstream>
#include <iterator>
#include <chrono>

using namespace FlintEngine;
using namespace FlintEngine::Presentation;

namespace
{
    id<MTLRenderPipelineState> Pipeline(MTKView* view, id<MTLLibrary> library, NSString* name, bool mesh)
    {
        MTLVertexDescriptor* _layout = [MTLVertexDescriptor vertexDescriptor];
        _layout.attributes[0].format = mesh ? MTLVertexFormatFloat3 : MTLVertexFormatFloat2;
        _layout.attributes[0].bufferIndex = 1;
        _layout.attributes[1].format = MTLVertexFormatFloat4;
        _layout.attributes[1].offset = offsetof(BatchVertex, color);
        _layout.attributes[1].bufferIndex = 1;
        _layout.layouts[1].stride = sizeof(BatchVertex);
        MTLRenderPipelineDescriptor* _desc = [MTLRenderPipelineDescriptor new];
        _desc.vertexDescriptor = _layout;
        _desc.vertexFunction = [library newFunctionWithName:[name stringByAppendingString:@"_vert"]];
        _desc.fragmentFunction = [library newFunctionWithName:[name stringByAppendingString:@"_frag"]];
        _desc.colorAttachments[0].pixelFormat = view.colorPixelFormat;
        _desc.depthAttachmentPixelFormat = view.depthStencilPixelFormat;
        NSError* _error = nil;
        auto _pipeline = [view.device newRenderPipelineStateWithDescriptor:_desc error:&_error];
        if (!_pipeline)
        {
            throw FlintStd::runtime_error(_error.localizedDescription.UTF8String);
        }
        return _pipeline;
    }

    void Draw(id<MTLRenderCommandEncoder> encoder, id<MTLRenderPipelineState> state, const PlayerBatch& batch)
    {
        if (batch.vertices.empty())
        {
            return;
        }
        auto _buffer = [state.device newBufferWithBytes:batch.vertices.data()
                                                length:batch.vertices.size() * sizeof(BatchVertex)
                                               options:MTLResourceStorageModeShared];
        if (!_buffer)
        {
            return;
        }
        [encoder setRenderPipelineState:state];
        [encoder setVertexBytes:batch.parameters.data() length:sizeof(batch.parameters) atIndex:0];
        [encoder setVertexBuffer:_buffer offset:0 atIndex:1];
        [encoder drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:batch.vertices.size()];
    }
}

@interface FlintMetalPlayer : NSObject<MTKViewDelegate, NSApplicationDelegate>
- (void)prepare:(MTKView*)view;
@end

@implementation FlintMetalPlayer
{
    id<MTLCommandQueue> m_queue;
    id<MTLRenderPipelineState> m_flat, m_mesh;
    id<MTLDepthStencilState> m_depth;
    FlintStd::unique_ptr<PlayerScene> m_scene;
    FlintStd::chrono::steady_clock::time_point m_start;
}

- (void)prepare:(MTKView*)view
{
    const auto _resources = std::filesystem::path(NSBundle.mainBundle.resourcePath.fileSystemRepresentation);
    FlintStd::ifstream _file(_resources / "main.flint", FlintStd::ios::binary);
    UTF8Text _text{ UTF8String(FlintStd::istreambuf_iterator<char>(_file), FlintStd::istreambuf_iterator<char>()) };
    Runtime::SceneProgram _program;
#ifdef FLINT_SCENE_AOT
    _program = Runtime::SceneProgram(Script::Assembly::AOTGame());
#elif defined(FLINT_PLAYER_ASSEMBLY)
    _program = Runtime::SceneProgram(Script::Assembly::Load(Path::FromNative(_resources / "Game.fassembly")));
#endif
    m_scene = FlintStd::make_unique<PlayerScene>(Runtime::SceneSerializer::Read(_text), FlintStd::move(_program));
    m_queue = [view.device newCommandQueue];
    NSError* _error = nil;
    auto _url = [NSBundle.mainBundle URLForResource:@"Flint" withExtension:@"metallib"];
    auto _library = [view.device newLibraryWithURL:_url error:&_error];
    if (!_library || !m_queue)
    {
        throw FlintStd::runtime_error("Cannot initialize Metal or load Flint.metallib");
    }
    view.depthStencilPixelFormat = MTLPixelFormatDepth32Float;
    MTLDepthStencilDescriptor* _depth = [MTLDepthStencilDescriptor new];
    _depth.depthCompareFunction = MTLCompareFunctionLess;
    _depth.depthWriteEnabled = YES;
    m_depth = [view.device newDepthStencilStateWithDescriptor:_depth];
    m_flat = Pipeline(view, _library, @"flint_flat", false);
    m_mesh = Pipeline(view, _library, @"flint_mesh", true);
    m_start = FlintStd::chrono::steady_clock::now();
}

- (void)drawInMTKView:(MTKView*)view
{
    const auto _size = view.drawableSize;
    if (_size.width < 1 || _size.height < 1)
    {
        return;
    }
    try
    {
        const FlintStd::chrono::duration<sf4> _time = FlintStd::chrono::steady_clock::now() - m_start;
        const auto& _frame = m_scene->Frame(static_cast<si4>(_size.width), static_cast<si4>(_size.height), _time.count());
        view.clearColor = MTLClearColorMake(0.06, 0.08, _frame.blue, 1);
        auto _pass = view.currentRenderPassDescriptor;
        auto _drawable = view.currentDrawable;
        if (!_pass || !_drawable)
        {
            return;
        }
        auto _command = [m_queue commandBuffer];
        auto _encoder = [_command renderCommandEncoderWithDescriptor:_pass];
        Draw(_encoder, m_flat, _frame.flat);
        [_encoder setDepthStencilState:m_depth];
        Draw(_encoder, m_mesh, _frame.mesh);
        [_encoder endEncoding];
        [_command presentDrawable:_drawable];
        [_command commit];
    }
    catch (const FlintStd::exception& error)
    {
        NSLog(@"Flint Player: %s", error.what());
        [NSApp terminate:nil];
    }
}

- (void)mtkView:(MTKView*)view drawableSizeWillChange:(CGSize)size
{
}
- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication*)sender
{
    return YES;
}
@end

int main()
{
    @autoreleasepool
    {
        try
        {
            auto _app = NSApplication.sharedApplication;
            [_app setActivationPolicy:NSApplicationActivationPolicyRegular];
            auto _device = MTLCreateSystemDefaultDevice();
            if (!_device)
            {
                return 1;
            }
            const auto _frame = NSMakeRect(0, 0, 960, 540);
            const auto _style = NSWindowStyleMaskTitled | NSWindowStyleMaskClosable | NSWindowStyleMaskResizable;
            auto _window = [[NSWindow alloc] initWithContentRect:_frame styleMask:_style backing:NSBackingStoreBuffered defer:NO];
            auto _view = [[MTKView alloc] initWithFrame:_frame device:_device];
            FlintMetalPlayer* _player __attribute__((objc_precise_lifetime)) = [FlintMetalPlayer new];
            [_player prepare:_view];
            _app.delegate = _player;
            _view.delegate = _player;
            _window.contentView = _view;
            _window.title = @"Flint Player";
            _window.releasedWhenClosed = NO;
            [_window center];
            [_window makeKeyAndOrderFront:nil];
            [_app activateIgnoringOtherApps:YES];
            [_app run];
            return 0;
        }
        catch (const FlintStd::exception& error)
        {
            NSLog(@"Flint Player: %s", error.what());
            return 1;
        }
    }
}
