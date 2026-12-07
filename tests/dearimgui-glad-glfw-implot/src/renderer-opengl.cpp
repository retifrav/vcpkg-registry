// OpenGL implementation of renderer.h

// C++
#include <string>
#include <iostream>

// GLFW
#include <glad/gl.h>
#include <GLFW/glfw3.h>

// Dear ImGui
#include <dearimgui/imgui.h>
#include <dearimgui/imgui_impl_glfw.h>
#include <dearimgui/imgui_impl_opengl3.h>

#include "renderer.h"

// this will be adjusted depending on the supported OpenGL version
static std::string glsl_version = "";

static GLFWwindow *glfWindow = NULL;

static void framebuffer_size_callback(GLFWwindow *window, int width, int height)
{
    glViewport(0, 0, width, height);
}

static bool initializeGLAD()
{
    // load all OpenGL function pointers with glad, as without it not all the OpenGL functions
    // will be available, such as glGetString(GL_RENDERER), and application might even segfault

    // old way (glad v0.1.36)
    /*
    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress))
    {
        std::cerr << "[ERROR] Couldn't initialize GLAD" << std::endl;
        return false;
    }
    else
    {
        std::cout << "[DEBUG] GLAD initialized" << std::endl;
    }

    std::cout << "[DEBUG] OpenGL renderer: " << glGetString(GL_RENDERER) << std::endl;
    std::cout << "[DEBUG] OpenGL from glad "
              << GLVersion.major << "." << GLVersion.minor
              << std::endl;
    */

    // new way (glad v2.0.8)
    int version = gladLoadGL(glfwGetProcAddress);
    if (version == 0)
    {
        std::cerr << "[ERROR] Failed to initialize OpenGL context with glad" << std::endl;
        return false;
    }
    else
    {
        std::cout << "[DEBUG] OpenGL from glad: "
                  << GLAD_VERSION_MAJOR(version)
                  << "."
                  << GLAD_VERSION_MINOR(version)
                  << std::endl;
    }

    return true;
}

void rendererSetWindowHints()
{
    glfwWindowHint(GLFW_DOUBLEBUFFER , 1);
    glfwWindowHint(GLFW_DEPTH_BITS, 24);
    glfwWindowHint(GLFW_STENCIL_BITS, 8);

#ifdef __APPLE__
    // GLSL 150 + GL 4.1
    glsl_version = "#version 410";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    // required on Mac OS
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
//#elif __linux__
//    // GLSL 150 + GL 4.3
//    glsl_version = "#version 430";
//    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
//    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
//#elif _WIN32
#else
    // GLSL 130 + GL 4.6
    glsl_version = "#version 460";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
#endif

    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
}

bool rendererInitialize(GLFWwindow *window)
{
    glfWindow = window;

    // watch window resizing
    glfwSetFramebufferSizeCallback(glfWindow, framebuffer_size_callback);

    glfwMakeContextCurrent(glfWindow);
    // VSync
    glfwSwapInterval(1);

    std::cout << "[DEBUG] OpenGL from GLFW "
              << glfwGetWindowAttrib(glfWindow, GLFW_CONTEXT_VERSION_MAJOR)
              << "."
              << glfwGetWindowAttrib(glfWindow, GLFW_CONTEXT_VERSION_MINOR)
              << std::endl;

    if (!initializeGLAD())
    {
        std::cerr << "[ERROR] glad initialization failed" << std::endl;
        return false;
    }

    return true;
}

bool rendererInitializeDearImGui(GLFWwindow *window)
{
    // setup platform/renderer bindings
    if (!ImGui_ImplGlfw_InitForOpenGL(window, true)) { return false; }
    if (!ImGui_ImplOpenGL3_Init(glsl_version.c_str())) { return false; }

    return true;
}

void rendererRenderFrame(void (*composeFrame)(), float backgroundR, float backgroundG, float backgroundB)
{
    // the frame starts with a clean scene
    glClearColor(backgroundR, backgroundG, backgroundB, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);

    // Dear ImGui frame
    ImGui_ImplOpenGL3_NewFrame();
    composeFrame();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(glfWindow);
}

void rendererShutdownDearImGui()
{
    ImGui_ImplOpenGL3_Shutdown();
}

void rendererShutdown()
{
    // the OpenGL context is destroyed together with the window
}
