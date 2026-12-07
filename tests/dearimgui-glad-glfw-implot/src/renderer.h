#pragma once

// everything that depends on the graphics API, implemented once per API:
//
// - renderer-opengl.cpp;
// - renderer-vulkan.cpp;
// - renderer-metal.mm.
//
// CMake picks one by the `RENDERER` option.

struct GLFWwindow;

// sets the window hints this graphics API needs, called before glfwCreateWindow()
void rendererSetWindowHints();

// creates the graphics context or device for the created window
bool rendererInitialize(GLFWwindow *window);

// initializes Dear ImGui platform (GLFW) and renderer backends, called
// after ImGui::CreateContext()
bool rendererInitializeDearImGui(GLFWwindow *window);

// renders one frame: starts the renderer backend frame, calls composeFrame(), which builds
// the Dear ImGui frame and ends with ImGui::Render(), then draws the result over the background
// of the given color and presents it. The whole frame is done here (and not split in "begin"
// and "end") so that the Metal implementation can wrap it in a single autorelease pool
void rendererRenderFrame(
    void (*composeFrame)(),
    float backgroundR,
    float backgroundG,
    float backgroundB
);

// shuts down Dear ImGui renderer backend, called before ImGui_ImplGlfw_Shutdown()
void rendererShutdownDearImGui();

// destroys the graphics context or device, called after ImGui::DestroyContext()
// and before glfwDestroyWindow()
void rendererShutdown();
