#include "../extern/imgui/imgui.h"
#include "../extern/imgui/backends/imgui_impl_glfw.h"
#include "../extern/imgui/backends/imgui_impl_opengl3.h"

#include <GLFW/glfw3.h>
#include <vector>
#include <string>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <mutex>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

std::vector<std::string> logs;
std::mutex logMutex;
bool jobRunning = false;

char exeDir[512] = "";
char apkPath[512] = "";
char decompiledPath[512] = "";
char apkName[256] = "";

char keystorePath[512] = "";
char keystoreAlias[128] = "";
char keystorePass[128] = "";
char uberSignerPath[512] = "";

std::string decompiledRoot;
std::string recompiledRoot;
std::string settingsFile;

void AddLog(const std::string& s)
{
    std::lock_guard<std::mutex> lock(logMutex);
    logs.push_back(s);
}

std::string RunAndCapture(const char* cmd)
{
    std::string result;
    FILE* pipe = popen(cmd, "r");
    if (!pipe) return result;

    char buffer[256];
    while (fgets(buffer, sizeof(buffer), pipe)) result += buffer;
    pclose(pipe);

    while (!result.empty() && (result.back() == '\n')) result.pop_back();
    return result;
}

void RunCommandAsync(const std::string& cmd)
{
    jobRunning = true;
    std::thread([cmd](){
        AddLog("> " + cmd);
        FILE* pipe = popen((cmd + " 2>&1").c_str(), "r");
        if (!pipe)
        {
            AddLog("Failed to execute command");
            jobRunning = false;
            return;
        }

        char buffer[256];
        while (fgets(buffer, sizeof(buffer), pipe)) AddLog(buffer);

        pclose(pipe);
        jobRunning = false;
    }).detach();
}

void SaveSettings()
{
    std::ofstream f(settingsFile);
    if (!f.is_open()) return;
    f << apkPath << "\n" << keystorePath << "\n" << keystoreAlias << "\n" << keystorePass << "\n";
}

void LoadSettings()
{
    std::ifstream f(settingsFile);
    if (!f.is_open()) return;
    f.getline(apkPath, sizeof(apkPath));
    f.getline(keystorePath, sizeof(keystorePath));
    f.getline(keystoreAlias, sizeof(keystoreAlias));
    f.getline(keystorePass, sizeof(keystorePass));
}

void SelectAPK()
{
    std::string path = RunAndCapture("zenity --file-selection --title='Select APK' --file-filter='*.apk'");
    if (path.empty()) return;

    snprintf(apkPath, sizeof(apkPath), "%s", path.c_str());

    const char* file = strrchr(apkPath, '/');
    file = file ? file + 1 : apkPath;

    strncpy(apkName, file, sizeof(apkName));
    char* dot = strrchr(apkName, '.');
    if (dot) *dot = 0;

    snprintf(decompiledPath, sizeof(decompiledPath), "%s/%s", decompiledRoot.c_str(), apkName);
}

int main(int argc, char** argv)
{
    fs::path exePath = fs::canonical(argv[0]);
    fs::path exeDirPath = exePath.parent_path();
    snprintf(exeDir, sizeof(exeDir), "%s", exeDirPath.c_str());

    decompiledRoot = (fs::path(exeDir) / "Decompiled").string();
    recompiledRoot = (fs::path(exeDir) / "Recompiled").string();
    settingsFile = (fs::path(exeDir) / "settings.txt").string();
    snprintf(uberSignerPath, sizeof(uberSignerPath), "%s/uber-apk-signer.jar", exeDir);

    if (!fs::exists(decompiledRoot)) fs::create_directories(decompiledRoot);
    if (!fs::exists(recompiledRoot)) fs::create_directories(recompiledRoot);

    LoadSettings();

    if (!glfwInit()) return 1;

    const char* glsl_version = "#version 130";
    GLFWwindow* window = glfwCreateWindow(1100, 700, "Linux APK Tool", nullptr, nullptr);
    if (!window) return 1;

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    while (!glfwWindowShouldClose(window))
    {
        glfwPollEvents();
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        int w, h;
        glfwGetFramebufferSize(window, &w, &h);
        ImGui::SetNextWindowPos(ImVec2(0,0));
        ImGui::SetNextWindowSize(ImVec2((float)w,(float)h));

        ImGui::Begin("Main", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

        ImGui::Text("Linux APK Tool");
        ImGui::Separator();

        ImGuiStyle& style = ImGui::GetStyle();
        float oldRounding = style.FrameRounding;
        style.FrameRounding = 6.0f;

        bool disabled = jobRunning;

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("APK", apkPath, sizeof(apkPath));
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        ImGui::SameLine();
        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        if (ImGui::Button("Browse APK")) SelectAPK();
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("Decompiled Folder", decompiledPath, sizeof(decompiledPath), ImGuiInputTextFlags_ReadOnly);
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        if (ImGui::Button("Decompile"))
        {
            std::stringstream ss;
            ss << "java -jar \"" << exeDir << "/apktool.jar\" d \"" << apkPath << "\" -o \"" << decompiledPath << "\" -f";
            RunCommandAsync(ss.str());
        }
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        if (ImGui::Button("Recompile"))
        {
            std::stringstream ss;
            ss << "java -jar \"" << exeDir << "/apktool.jar\" b \"" << decompiledPath << "\" && cp \""
               << decompiledPath << "/dist/" << apkName << ".apk\" \"" << recompiledRoot << "/" << apkName << ".apk\"";
            RunCommandAsync(ss.str());
        }
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("Uber Signer JAR", uberSignerPath, sizeof(uberSignerPath));
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("Keystore Path", keystorePath, sizeof(keystorePath));
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("Alias", keystoreAlias, sizeof(keystoreAlias));
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (disabled) { ImGui::PushItemFlag(ImGuiItemFlags_Disabled,true); ImGui::PushStyleVar(ImGuiStyleVar_Alpha,0.5f); }
        ImGui::InputText("Keystore Pass", keystorePass, sizeof(keystorePass), ImGuiInputTextFlags_Password);
        if (disabled) { ImGui::PopItemFlag(); ImGui::PopStyleVar(); }

        if (!jobRunning && ImGui::Button("Sign Recompiled APK"))
        {
            std::stringstream ss;
            ss << "java -jar \"" << uberSignerPath << "\" -a \"" << recompiledRoot
               << "\" --ks \"" << keystorePath << "\" --ksAlias " << keystoreAlias
               << " --ksPass " << keystorePass << " --ksKeyPass " << keystorePass << " --allowResign --overwrite";
            RunCommandAsync(ss.str());
        }

        ImGui::Separator();

        if (ImGui::Button("Open Decompiled Folder"))
        {
            std::stringstream ss;
            ss << "xdg-open \"" << decompiledRoot << "\"";
            RunCommandAsync(ss.str());
        }
        ImGui::SameLine();
        if (ImGui::Button("Open Recompiled Folder"))
        {
            std::stringstream ss;
            ss << "xdg-open \"" << recompiledRoot << "\"";
            RunCommandAsync(ss.str());
        }
        ImGui::SameLine();
        if (ImGui::Button("Clear"))
        {
            apkPath[0]=0; decompiledPath[0]=0; apkName[0]=0;
            keystorePath[0]=0; keystoreAlias[0]=0; keystorePass[0]=0;
        }

        if (jobRunning)
            ImGui::TextColored(ImVec4(1,0.5f,0,1),"Job running...");

        ImGui::Separator();
        ImGui::Text("Logs");
        ImGui::BeginChild("Logs", ImVec2(0,0), true, ImGuiWindowFlags_None);
        logMutex.lock();
        for (size_t i=0;i<logs.size();i++) ImGui::TextUnformatted(logs[i].c_str());
        logMutex.unlock();
        ImGui::EndChild();

        ImGui::End();

        ImGui::Render();
        glViewport(0,0,w,h);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);

        SaveSettings();
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
