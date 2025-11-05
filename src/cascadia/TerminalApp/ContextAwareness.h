#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <filesystem>

namespace winrt::TerminalApp::implementation
{
    class ContextAwareness
    {
    public:
        ContextAwareness();
        ~ContextAwareness();

        // 初始化上下文感知模块
        void Initialize();

        // 检测当前工作目录的类型
        std::string DetectWorkingDirectoryType(const std::filesystem::path& directory);

        // 获取当前环境变量
        std::unordered_map<std::string, std::string> GetEnvironmentVariables();

        // 获取当前运行的进程
        std::vector<std::string> GetRunningProcesses();

        // 检测是否为Python项目
        bool IsPythonProject(const std::filesystem::path& directory);

        // 检测是否为Git仓库
        bool IsGitRepository(const std::filesystem::path& directory);

        // 检测是否为Node.js项目
        bool IsNodeJsProject(const std::filesystem::path& directory);

        // 检测是否为.NET项目
        bool IsDotNetProject(const std::filesystem::path& directory);

    private:
        // 缓存当前上下文信息，避免重复检测
        std::string _cachedWorkingDirectory;
        std::string _cachedDirectoryType;
        std::unordered_map<std::string, std::string> _cachedEnvironmentVariables;
        std::vector<std::string> _cachedRunningProcesses;

        // 刷新上下文信息
        void RefreshContext();
    };
}