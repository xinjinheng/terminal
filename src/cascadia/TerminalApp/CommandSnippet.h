#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <functional>

namespace winrt::TerminalApp::implementation
{
    // 命令片段参数
    struct CommandSnippetParameter
    {
        std::string Name;
        std::string Description;
        std::string DefaultValue;
        bool Required;
    };

    // 命令片段
    struct CommandSnippet
    {
        std::string Id;
        std::string Name;
        std::string Description;
        std::string Shell;
        std::string Command;
        std::vector<CommandSnippetParameter> Parameters;
        std::unordered_map<std::string, std::string> Tags;
        int Popularity;
        std::vector<std::string> Dependencies;
        std::function<bool()> Condition;
    };

    // 命令片段编排结果
    struct OrchestratedCommand
    {
        std::string Id;
        std::string Name;
        std::string Command;
        std::vector<std::string> Dependencies;
        std::vector<std::string> Conditions;
    };
}