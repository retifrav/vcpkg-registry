// C++
#include <string>
#include <iostream>
#include <filesystem>

// GLFW, without any graphics API headers, as those are needed only in the renderer implementation
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

// Dear ImGui
#include <dearimgui/imgui.h>
#include <dearimgui/imgui_stdlib.h>
#include <dearimgui/imgui_impl_glfw.h>

// ImPlot
#include <implot/implot.h>

#include "functions.h"
#include "imgui-style.h"
#include "renderer.h"

std::string programName = "GLFW and Dear ImGui";
int windowWidth = 1200,
    windowHeight = 800;
float highDPIscaleFactor = 1.0;
float backgroundR = 170 / 255.0f,
      backgroundG = 0 / 255.0f,
      backgroundB = 255 / 255.0f;
std::filesystem::path currentPath = ".";
std::filesystem::path basePath = ".";
std::string fontName = "JetBrainsMono-ExtraLight.ttf";

GLFWwindow *glfWindow = NULL;

int counter = 0;

bool show_demo_window_dearimgui = false,
     show_demo_window_implot = false,
     show_another_window = false,
     show_implot_window = false;

static void glfw_error_callback(int error, const char *description)
{
    std::cerr << "[ERROR] GLFW error: "
              << error << ", "
              << description
              << std::endl;
}

void teardown()
{
    ImPlot::DestroyContext();

    rendererShutdownDearImGui();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    rendererShutdown();

    if (glfWindow != NULL) { glfwDestroyWindow(glfWindow); }
    glfwTerminate();
}

bool initializeGLFW()
{
    glfwSetErrorCallback(glfw_error_callback);

    if (!glfwInit())
    {
        std::cerr << "[ERROR] Couldn't initialize GLFW" << std::endl;
        return false;
    }
    else
    {
        std::cout << "[DEBUG] GLFW initialized" << std::endl;
    }

    // OpenGL version and profile, or no OpenGL context at all for other graphics APIs
    rendererSetWindowHints();

#ifdef __APPLE__
    // to prevent 1200x800 from becoming 2400x1600
    // and some other weird resizings
    glfwWindowHint(GLFW_COCOA_RETINA_FRAMEBUFFER, GLFW_FALSE);
#else
    // if it's a HighDPI monitor, try to scale everything
    GLFWmonitor *monitor = glfwGetPrimaryMonitor();
    float xscale, yscale;
    glfwGetMonitorContentScale(monitor, &xscale, &yscale);
    std::cout << "[DEBUG] Monitor scale: " << xscale << "x" << yscale << std::endl;
    if (xscale > 1 || yscale > 1)
    {
        highDPIscaleFactor = xscale;
        glfwWindowHint(GLFW_SCALE_TO_MONITOR, GLFW_TRUE);
    }
#endif

    std::cout << "[DEBUG] HighDPI scaling factor: " << highDPIscaleFactor << std::endl;

    //const GLFWvidmode *mode = glfwGetVideoMode(monitor);
    //glfwWindowHint(GLFW_MAXIMIZED, GLFW_TRUE);
    glfWindow = glfwCreateWindow(
        windowWidth,//mode->width,
        windowHeight,//mode->height,
        programName.c_str(),
        NULL,//monitor
        NULL
    );
    if (!glfWindow)
    {
        std::cerr << "[ERROR] Couldn't create a GLFW window" << std::endl;
        return false;
    }

    glfwSetWindowPos(glfWindow, 100, 100);
    glfwSetWindowSizeLimits(
        glfWindow,
        static_cast<int>(900 * highDPIscaleFactor),
        static_cast<int>(500 * highDPIscaleFactor),
        GLFW_DONT_CARE,
        GLFW_DONT_CARE
    );

    return true;
}

bool initializeDearImGui()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO(); (void)io;

    io.Fonts->AddFontFromFileTTF(
        fontName.c_str(),
        24.0f * highDPIscaleFactor,
        NULL,
        NULL
    );
    setImGuiStyle(highDPIscaleFactor);

    // setup platform/renderer bindings
    if (!rendererInitializeDearImGui(glfWindow)) { return false; }

    return true;
}

// called by rendererRenderFrame() after it has started the renderer backend frame
void composeDearImGuiFrame()
{
    ImGui_ImplGlfw_NewFrame();

    ImGui::NewFrame();

    // a window is defined by Begin/End pair
    {
        int glfw_width = 0, glfw_height = 0, controls_width = 0;
        // get the window size as a base for calculating widgets geometry
        glfwGetFramebufferSize(glfWindow, &glfw_width, &glfw_height);
        controls_width = glfw_width;
        // make controls widget width to be 1/3 of the main window width
        if ((controls_width /= 3) < 300) { controls_width = 300; }

        // position the controls widget in the top-right corner with some margin
        ImGui::SetNextWindowPos(
            ImVec2(
                10 * highDPIscaleFactor,
                10 * highDPIscaleFactor
            ),
            ImGuiCond_Always
        );
        // here we set the calculated width and also make the height to be
        // be the height of the main window also with some margin
        ImGui::SetNextWindowSize(
            ImVec2(
                static_cast<float>(controls_width),
                static_cast<float>(glfw_height - 15 * highDPIscaleFactor)
            ),
            ImGuiCond_Always
        );

        ImGui::SetNextWindowBgAlpha(0.7f);
        // create a window and append into it
        ImGui::Begin("Controls", NULL, ImGuiWindowFlags_NoResize);

        ImGui::Dummy(ImVec2(0.0f, 1.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "Time");
        ImGui::Text("%s", currentTime(std::chrono::system_clock::now()).c_str());

        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "Application");
        ImGui::Text("Main window width: %d", glfw_width);
        ImGui::Text("Main window height: %d", glfw_height);

        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "GLFW");
        ImGui::TextWrapped("%s", glfwGetVersionString());

        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "Dear ImGui");
        ImGui::Text("%s", IMGUI_VERSION);

        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "ImPlot");
        ImGui::Text("%s", IMPLOT_VERSION);

        // which graphics API renders this, and which GLFW version (in brackets)
        // the platform backend was compiled against
        ImGui::Dummy(ImVec2(0.0f, 3.0f));
        ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "Backends");
        ImGui::TextWrapped("%s", ImGui::GetIO().BackendPlatformName);
        ImGui::TextWrapped("%s", ImGui::GetIO().BackendRendererName);

        ImGui::Dummy(ImVec2(0.0f, 10.0f));
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0.0f, 10.0f));

        // buttons and most other widgets return true when clicked/edited/activated
        if (ImGui::Button("Counter button"))
        {
            std::cout << "counter button clicked" << std::endl;
            counter++;
            if (counter == 9) { ImGui::OpenPopup("Easter egg"); }
        }
        ImGui::SameLine();
        ImGui::Text("counter = %d", counter);

        if (ImGui::BeginPopupModal("Easter egg", NULL))
        {
            ImGui::Text("Ho-ho, you found me!");

            if (ImGui::Button("Buy Ultimate Orb"))
            {
                std::cout << "easter egg window | close button clicked" << std::endl;
                ImGui::CloseCurrentPopup();
            }

            ImGui::EndPopup();
        }

        ImGui::Checkbox("showing a custom window", &show_another_window);
        if (show_another_window)
        {
            ImGui::SetNextWindowSize(
                ImVec2(
                    300.0f * highDPIscaleFactor,
                    200.0f * highDPIscaleFactor
                ),
                ImGuiCond_FirstUseEver // after first launch it will use values from imgui.ini
            );
            // the window will have a closing button that will clear the bool variable
            ImGui::Begin("A custom window", &show_another_window);

            ImGui::Dummy(ImVec2(0.0f, 1.0f));
            ImGui::TextColored(ImVec4(1.0f, 0.0f, 1.0f, 1.0f), "Some label");

            ImGui::TextColored(ImVec4(128 / 255.0f, 128 / 255.0f, 128 / 255.0f, 1.0f), "%s", "another label");
            ImGui::Dummy(ImVec2(0.0f, 0.5f));

            ImGui::Dummy(ImVec2(0.0f, 1.0f));
            if (ImGui::Button("Close"))
            {
                std::cout << "custom window | close button clicked" << std::endl;
                show_another_window = false;
            }

            ImGui::End();
        }

        ImGui::Dummy(ImVec2(0.0f, 15.0f));

        // default Dear ImGui demo window
        if (show_demo_window_dearimgui)
        {
            ImGui::ShowDemoWindow(&show_demo_window_dearimgui);
        }
        else
        {
            if (ImGui::Button("Open default Dear ImGui demo"))
            {
                show_demo_window_dearimgui = true;
            }
        }

        // default ImPlot demo window
        if (show_demo_window_implot)
        {
            ImPlot::ShowDemoWindow(&show_demo_window_implot);
        }
        else
        {
            if (ImGui::Button("Open default ImPlot demo"))
            {
                show_demo_window_implot = true;
            }
        }

        ImGui::End();
    }

    ImGui::Render();
}

int main(int argc, char *argv[])
{
    std::cout << "["
              << currentTime(std::chrono::system_clock::now())
              << "] "
              << "Start\n- - -\n\n";

    // setting paths to resources
    currentPath = std::filesystem::current_path();
    //std::cout << "[DEBUG] Current working directory: " << currentPath << std::endl;
    //basePath = std::filesystem::path(argv[0]).parent_path();
    basePath = std::filesystem::path(argv[0]).remove_filename();
#ifndef _WIN32 // on Windows argv[0] is absolute path
    basePath = currentPath / basePath;
#endif
    //std::cout << "[DEBUG] Executable name/path: " << argv[0] << std::endl
    //          << "parent path: " << basePath << std::endl << std::endl;
    fontName = (basePath / fontName).string();

    if (!initializeGLFW())
    {
        std::cerr << "[ERROR] GLFW initialization failed" << std::endl;
        return EXIT_FAILURE;
    }

    if (!rendererInitialize(glfWindow))
    {
        std::cerr << "[ERROR] Renderer initialization failed" << std::endl;
        return EXIT_FAILURE;
    }

    if (!initializeDearImGui())
    {
        std::cerr << "[ERROR] Dear ImGui initialization failed" << std::endl;
        return EXIT_FAILURE;
    }

    // rendering loop
    while (!glfwWindowShouldClose(glfWindow))
    {
        // clean scene, Dear ImGui frame and presenting it
        rendererRenderFrame(composeDearImGuiFrame, backgroundR, backgroundG, backgroundB);

        // continuous rendering, even if window is not visible or minimized
        glfwPollEvents();
        // or you can sleep the thread until there are some events
        // in case of running animations (glTF, for example), also call glfwPostEmptyEvent() in render()
        //glfwWaitEvents();
    }

    teardown();

    std::cout << "\n- - -\n"
              << "["
              << currentTime(std::chrono::system_clock::now())
              << "] "
              << "Quit\n";
    
    return 0;
}
