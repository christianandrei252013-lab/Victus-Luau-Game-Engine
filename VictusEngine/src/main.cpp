#define GLFW_INCLUDE_NONE
#include <glad/gl.h>

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commdlg.h>

#include <GLFW/glfw3.h>
#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3native.h>

#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <ImGuizmo.h>

#include <glm/glm.hpp>
#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <string>
#include <utility>

namespace {

constexpr int kInitialWidth = 1600;
constexpr int kInitialHeight = 900;
constexpr const char* kWindowTitle = "Victus Luau Game Engine";
constexpr const char* kProjectExtension = "vproj";
constexpr const char* kProjectFormatId = "victus-vproj";
constexpr int kProjectFormatVersion = 1;

struct Project {
    std::string name = "Untitled";
    std::string path;
    bool dirty = false;
};

struct AppState {
    GLFWwindow* window = nullptr;
    Project project;
    std::string status = "Ready";
    char nameBuffer[256] = {};
};

void GlfwErrorCallback(int code, const char* description) {
    std::fprintf(stderr, "GLFW error %d: %s\n", code, description);
}

void SetProject(AppState& app, Project project) {
    app.project = std::move(project);
    std::snprintf(app.nameBuffer, sizeof(app.nameBuffer), "%s", app.project.name.c_str());
}

std::optional<std::string> ShowOpenDialog(HWND owner) {
    char file[MAX_PATH] = {};

    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = "Victus Project (*.vproj)\0*.vproj\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = kProjectExtension;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameA(&ofn)) {
        return std::string(file);
    }
    return std::nullopt;
}

std::optional<std::string> ShowSaveDialog(HWND owner, const std::string& suggestedName) {
    char file[MAX_PATH] = {};
    std::snprintf(file, sizeof(file), "%s.%s", suggestedName.c_str(), kProjectExtension);

    OPENFILENAMEA ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFilter = "Victus Project (*.vproj)\0*.vproj\0All Files (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = kProjectExtension;
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetSaveFileNameA(&ofn)) {
        return std::string(file);
    }
    return std::nullopt;
}

bool WriteProjectFile(const Project& project, const std::string& path, std::string& status) {
    nlohmann::json doc;
    doc["format"] = kProjectFormatId;
    doc["version"] = kProjectFormatVersion;
    doc["name"] = project.name;

    std::ofstream out(path, std::ios::trunc);
    if (!out) {
        status = "Could not write " + path;
        return false;
    }
    out << doc.dump(4) << '\n';
    if (!out) {
        status = "Failed while writing " + path;
        return false;
    }

    status = "Saved " + path;
    return true;
}

bool ReadProjectFile(const std::string& path, Project& outProject, std::string& status) {
    std::ifstream in(path);
    if (!in) {
        status = "Could not open " + path;
        return false;
    }

    try {
        nlohmann::json doc = nlohmann::json::parse(in);
        if (doc.value("format", std::string{}) != kProjectFormatId) {
            status = "Not a Victus project: " + path;
            return false;
        }

        Project loaded;
        loaded.name = doc.value("name", std::string("Untitled"));
        loaded.path = path;
        loaded.dirty = false;
        outProject = std::move(loaded);

        status = "Opened " + path;
        return true;
    } catch (const nlohmann::json::exception& e) {
        status = std::string("Failed to parse project: ") + e.what();
        return false;
    }
}

void NewProject(AppState& app) {
    SetProject(app, Project{});
    app.status = "Created new project";
}

void OpenProject(AppState& app) {
    auto chosen = ShowOpenDialog(glfwGetWin32Window(app.window));
    if (!chosen) {
        return;
    }

    Project loaded;
    if (ReadProjectFile(*chosen, loaded, app.status)) {
        SetProject(app, std::move(loaded));
    }
}

void SaveProject(AppState& app) {
    std::string path = app.project.path;

    if (path.empty()) {
        auto chosen = ShowSaveDialog(glfwGetWin32Window(app.window), app.project.name);
        if (!chosen) {
            return;
        }
        path = *chosen;
    }

    if (WriteProjectFile(app.project, path, app.status)) {
        app.project.path = path;
        app.project.dirty = false;
    }
}

void BuildDefaultLayout(ImGuiID dockspaceId, ImVec2 size) {
    ImGui::DockBuilderRemoveNode(dockspaceId);
    ImGui::DockBuilderAddNode(dockspaceId, ImGuiDockNodeFlags_DockSpace);
    ImGui::DockBuilderSetNodeSize(dockspaceId, size);

    ImGuiID explorerNode = 0;
    ImGuiID remainderNode = 0;
    ImGui::DockBuilderSplitNode(dockspaceId, ImGuiDir_Left, 0.20f, &explorerNode, &remainderNode);

    ImGuiID propertiesNode = 0;
    ImGuiID viewportNode = 0;
    ImGui::DockBuilderSplitNode(remainderNode, ImGuiDir_Right, 0.28f, &propertiesNode, &viewportNode);

    ImGui::DockBuilderDockWindow("Explorer", explorerNode);
    ImGui::DockBuilderDockWindow("Properties", propertiesNode);
    ImGui::DockBuilderDockWindow("Viewport", viewportNode);
    ImGui::DockBuilderFinish(dockspaceId);
}

void DrawMainMenu(AppState& app) {
    const ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_N)) {
        NewProject(app);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_O)) {
        OpenProject(app);
    }
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_S)) {
        SaveProject(app);
    }

    if (ImGui::BeginMainMenuBar()) {
        if (ImGui::BeginMenu("File")) {
            if (ImGui::MenuItem("New Project (.vproj)", "Ctrl+N")) {
                NewProject(app);
            }
            if (ImGui::MenuItem("Open .vproj...", "Ctrl+O")) {
                OpenProject(app);
            }
            if (ImGui::MenuItem("Save .vproj", "Ctrl+S")) {
                SaveProject(app);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exit")) {
                glfwSetWindowShouldClose(app.window, GLFW_TRUE);
            }
            ImGui::EndMenu();
        }
        ImGui::EndMainMenuBar();
    }
}

void DrawExplorerPanel(const AppState& app) {
    ImGui::Begin("Explorer");
    if (ImGui::TreeNodeEx("Workspace", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::BulletText("%s%s", app.project.name.c_str(), app.project.dirty ? " *" : "");
        ImGui::TreePop();
    }
    ImGui::End();
}

void DrawPropertiesPanel(AppState& app) {
    ImGui::Begin("Properties");
    if (ImGui::InputText("Project name", app.nameBuffer, sizeof(app.nameBuffer))) {
        app.project.name = app.nameBuffer;
        app.project.dirty = true;
    }
    ImGui::Text("Path: %s", app.project.path.empty() ? "(unsaved)" : app.project.path.c_str());
    ImGui::End();
}

void DrawViewportPanel(const AppState& app) {
    ImGui::Begin("Viewport");
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const glm::vec2 region(avail.x, avail.y);
    ImGui::Text("Viewport region: %.0f x %.0f", region.x, region.y);
    ImGui::Separator();
    ImGui::TextDisabled("%s", app.status.c_str());
    ImGui::End();
}

void RenderUi(AppState& app) {
    ImGuiViewport* viewport = ImGui::GetMainViewport();

    DrawMainMenu(app);

    const ImGuiID dockspaceId = ImGui::GetID("VictusDockSpace");
    if (ImGui::DockBuilderGetNode(dockspaceId) == nullptr) {
        BuildDefaultLayout(dockspaceId, viewport->WorkSize);
    }
    ImGui::DockSpaceOverViewport(dockspaceId, viewport);

    DrawExplorerPanel(app);
    DrawPropertiesPanel(app);
    DrawViewportPanel(app);
}

}  // namespace

int main() {
    glfwSetErrorCallback(GlfwErrorCallback);

    if (!glfwInit()) {
        std::fprintf(stderr, "Failed to initialize GLFW\n");
        return EXIT_FAILURE;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);

    GLFWwindow* window = glfwCreateWindow(kInitialWidth, kInitialHeight, kWindowTitle, nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "Failed to create GLFW window\n");
        glfwTerminate();
        return EXIT_FAILURE;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGL(glfwGetProcAddress)) {
        std::fprintf(stderr, "Failed to initialize GLAD (OpenGL 4.6 Core)\n");
        glfwDestroyWindow(window);
        glfwTerminate();
        return EXIT_FAILURE;
    }

    std::printf("OpenGL %s | %s\n",
                reinterpret_cast<const char*>(glGetString(GL_VERSION)),
                reinterpret_cast<const char*>(glGetString(GL_RENDERER)));

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;

    ImGui::StyleColorsDark();

    ImGuiStyle& style = ImGui::GetStyle();
    if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
        style.WindowRounding = 0.0f;
        style.Colors[ImGuiCol_WindowBg].w = 1.0f;
    }

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 460");

    AppState app;
    app.window = window;
    SetProject(app, Project{});

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        if (glfwGetWindowAttrib(window, GLFW_ICONIFIED)) {
            continue;
        }

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGuizmo::BeginFrame();

        RenderUi(app);

        ImGui::Render();

        int framebufferWidth = 0;
        int framebufferHeight = 0;
        glfwGetFramebufferSize(window, &framebufferWidth, &framebufferHeight);
        glViewport(0, 0, framebufferWidth, framebufferHeight);
        glClearColor(0.10f, 0.10f, 0.11f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        if (io.ConfigFlags & ImGuiConfigFlags_ViewportsEnable) {
            GLFWwindow* backupContext = glfwGetCurrentContext();
            ImGui::UpdatePlatformWindows();
            ImGui::RenderPlatformWindowsDefault();
            glfwMakeContextCurrent(backupContext);
        }

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return EXIT_SUCCESS;
}
