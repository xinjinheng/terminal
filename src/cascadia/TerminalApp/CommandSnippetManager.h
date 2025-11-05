#pragma once

#include "ContextAwareness.h"
#include "CommandSnippet.h"
#include <string>
#include <vector>
#include <unordered_map>
#include <memory>
#include <filesystem>

namespace winrt::TerminalApp::implementation
{
    class CommandSnippetManager
    {
    public:
        CommandSnippetManager(std::shared_ptr<ContextAwareness> contextAwareness);
        ~CommandSnippetManager();

        // 初始化命令片段管理器
        void Initialize();

        // 加载命令片段
        void LoadSnippets();

        // 保存命令片段
        void SaveSnippets();

        // 添加自定义命令片段
        void AddCustomSnippet(const CommandSnippet& snippet);

        // 根据ID获取命令片段
        std::shared_ptr<CommandSnippet> GetSnippetById(const std::string& id) const;

        // 根据标签获取命令片段
        std::vector<std::shared_ptr<CommandSnippet>> GetSnippetsByTag(const std::string& tag) const;

        // 根据上下文推荐命令片段
        std::vector<std::shared_ptr<CommandSnippet>> RecommendSnippets() const;

        // 根据用户输入的命令推荐相关片段
        std::vector<std::shared_ptr<CommandSnippet>> RecommendSnippetsForCommand(const std::string& command) const;

        // 编排命令片段
        std::vector<OrchestratedCommand> OrchestrateSnippets(const std::vector<std::string>& snippetIds) const;

        // 预测命令执行时间
        double PredictExecutionTime(const std::string& command) const;

        // 模拟执行命令序列
        std::vector<std::string> SimulateExecution(const std::vector<OrchestratedCommand>& commands) const;

    private:
        std::shared_ptr<ContextAwareness> _contextAwareness;
        std::unordered_map<std::string, std::shared_ptr<CommandSnippet>> _snippets;
        std::unordered_map<std::string, std::vector<std::shared_ptr<CommandSnippet>>> _snippetsByTag;
        std::filesystem::path _snippetsDirectory;
        std::filesystem::path _customSnippetsFile;

        // 加载内置命令片段
        void LoadBuiltInSnippets();

        // 加载用户自定义命令片段
        void LoadCustomSnippets();

        // 计算片段与当前上下文的匹配度
        double CalculateMatchScore(const CommandSnippet& snippet) const;

        // 解决片段拼接冲突
        std::vector<OrchestratedCommand> ResolveConflicts(const std::vector<OrchestratedCommand>& commands) const;

        // 替换命令中的参数
        std::string ReplaceParameters(const CommandSnippet& snippet, const std::unordered_map<std::string, std::string>& parameters) const;
    };
}