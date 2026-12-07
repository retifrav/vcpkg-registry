// Metal implementation of renderer.h (Mac OS only, compiled with Automatic Reference Counting)
//
// Adapted from Dear ImGui's examples/example_glfw_metal/main.mm
// (v1.93.1, MIT license, Copyright (c) 2014-2026 Omar Cornut)

// C++
#include <iostream>

// GLFW, with access to the native Cocoa window
#define GLFW_INCLUDE_NONE
#define GLFW_EXPOSE_NATIVE_COCOA
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

// Metal
#import <Metal/Metal.h>
#import <QuartzCore/QuartzCore.h>

// Dear ImGui
#include <dearimgui/imgui.h>
#include <dearimgui/imgui_impl_glfw.h>
#include <dearimgui/imgui_impl_metal.h>

#include "renderer.h"

static GLFWwindow *glfWindow = NULL;

static id<MTLDevice> device = nil;
static id<MTLCommandQueue> commandQueue = nil;
static CAMetalLayer *layer = nil;
static MTLRenderPassDescriptor *renderPassDescriptor = nil;

void rendererSetWindowHints()
{
    // no OpenGL context, the window gets a Metal layer instead
    glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
}

bool rendererInitialize(GLFWwindow *window)
{
    glfWindow = window;

    device = MTLCreateSystemDefaultDevice();
    if (device == nil)
    {
        std::cerr << "[ERROR] No Metal device found" << std::endl;
        return false;
    }
    std::cout << "[DEBUG] Metal device: " << [device.name UTF8String] << std::endl;
    commandQueue = [device newCommandQueue];

    // render into a Metal layer of the window's content view
    NSWindow *nswin = glfwGetCocoaWindow(glfWindow);
    layer = [CAMetalLayer layer];
    layer.device = device;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    nswin.contentView.layer = layer;
    nswin.contentView.wantsLayer = YES;

    renderPassDescriptor = [MTLRenderPassDescriptor new];

    return true;
}

bool rendererInitializeDearImGui(GLFWwindow *window)
{
    if (!ImGui_ImplGlfw_InitForOther(window, true)) { return false; }
    if (!ImGui_ImplMetal_Init(device)) { return false; }

    return true;
}

void rendererRenderFrame(void (*composeFrame)(), float backgroundR, float backgroundG, float backgroundB)
{
    // the objects of this frame (drawable, command buffer and encoder) are autoreleased,
    // and nothing else drains a pool in this application, so they would accumulate without it
    @autoreleasepool
    {
        int width, height;
        glfwGetFramebufferSize(glfWindow, &width, &height);
        layer.drawableSize = CGSizeMake(width, height);
        id<CAMetalDrawable> drawable = [layer nextDrawable];
        // there is none, for instance, while the window is minimized
        if (drawable == nil) { return; }

        id<MTLCommandBuffer> commandBuffer = [commandQueue commandBuffer];
        // the frame starts with a clean scene
        renderPassDescriptor.colorAttachments[0].clearColor = MTLClearColorMake(backgroundR, backgroundG, backgroundB, 1.0);
        renderPassDescriptor.colorAttachments[0].texture = drawable.texture;
        renderPassDescriptor.colorAttachments[0].loadAction = MTLLoadActionClear;
        renderPassDescriptor.colorAttachments[0].storeAction = MTLStoreActionStore;
        id<MTLRenderCommandEncoder> renderEncoder = [commandBuffer renderCommandEncoderWithDescriptor:renderPassDescriptor];
        [renderEncoder pushDebugGroup:@"Dear ImGui"];

        // Dear ImGui frame
        ImGui_ImplMetal_NewFrame(renderPassDescriptor);
        composeFrame();
        ImGui_ImplMetal_RenderDrawData(ImGui::GetDrawData(), commandBuffer, renderEncoder);

        [renderEncoder popDebugGroup];
        [renderEncoder endEncoding];

        [commandBuffer presentDrawable:drawable];
        [commandBuffer commit];
    }
}

void rendererShutdownDearImGui()
{
    ImGui_ImplMetal_Shutdown();
}

void rendererShutdown()
{
    // with ARC, releasing the references is enough
    renderPassDescriptor = nil;
    layer = nil;
    commandQueue = nil;
    device = nil;
}
