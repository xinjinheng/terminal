#include "pch.h"
#include "CommandSnippetManager.h"
#include "ContextAwareness.h"
#include "CommandSnippet.h"
#include <fstream>
#include <sstream>
#include <json/json.h>
#include <algorithm>
#include <filesystem>
#include <unordered_map>
#include <vector>
#include <string>
#include <memory>
#include <stdexcept>

using namespace std;
using namespace std::filesystem;

namespace winrt::TerminalApp::implementation
{
    CommandSnippetManager::CommandSnippetManager(shared_ptr<ContextAwareness> contextAwareness)
        : _contextAwareness(contextAwareness)
    {
    }

    CommandSnippetManager::~CommandSnippetManager()
    {
    }

    void CommandSnippetManager::Initialize()
    {
        // 设置命令片段存储目录
        wchar_t appDataPath[MAX_PATH];
        if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, appDataPath)))
        {
            _snippetsDirectory = path(appDataPath) / L"Microsoft" / L"Windows Terminal" / L"Snippets";
            create_directories(_snippetsDirectory);
            _customSnippetsFile = _snippetsDirectory / L"custom_snippets.json";
        }
        else
        {
            // 如果无法获取AppData路径，使用当前工作目录
            _snippetsDirectory = current_path() / "snippets";
            create_directories(_snippetsDirectory);
            _customSnippetsFile = _snippetsDirectory / "custom_snippets.json";
        }

        // 加载命令片段
        LoadSnippets();
    }

    void CommandSnippetManager::LoadSnippets()
    {
        // 清空现有片段
        _snippets.clear();
        _snippetsByTag.clear();

        // 加载内置命令片段
        LoadBuiltInSnippets();

        // 加载用户自定义命令片段
        LoadCustomSnippets();
    }

    void CommandSnippetManager::SaveSnippets()
    {
        // 只保存用户自定义片段
        Json::Value customSnippets(Json::arrayValue);

        for (const auto& [id, snippet] : _snippets)
        {
            // 跳过内置片段
            if (id.find("built-in_") == 0)
            {
                continue;
            }

            Json::Value snippetJson;
            snippetJson["id"] = id;
            snippetJson["name"] = snippet->Name;
            snippetJson["description"] = snippet->Description;
            snippetJson["shell"] = snippet->Shell;
            snippetJson["command"] = snippet->Command;
            snippetJson["popularity"] = snippet->Popularity;

            // 保存参数
            Json::Value parameters(Json::arrayValue);
            for (const auto& param : snippet->Parameters)
            {
                Json::Value paramJson;
                paramJson["name"] = param.Name;
                paramJson["description"] = param.Description;
                paramJson["defaultValue"] = param.DefaultValue;
                paramJson["required"] = param.Required;
                parameters.append(paramJson);
            }
            snippetJson["parameters"] = parameters;

            // 保存标签
            Json::Value tags(Json::arrayValue);
            for (const auto& tag : snippet->Tags)
            {
                tags.append(tag.first);
            }
            snippetJson["tags"] = tags;

            // 保存依赖
            Json::Value dependencies(Json::arrayValue);
            for (const auto& dep : snippet->Dependencies)
            {
                dependencies.append(dep);
            }
            snippetJson["dependencies"] = dependencies;

            customSnippets.append(snippetJson);
        }

        // 保存到文件
        ofstream file(_customSnippetsFile);
        if (file.is_open())
        {
            Json::StreamWriterBuilder builder;
            builder["commentStyle"] = "None";
            builder["indentation"] = "    ";
            unique_ptr<Json::StreamWriter> writer(builder.newStreamWriter());
            writer->write(customSnippets, &file);
            file.close();
        }
    }

    void CommandSnippetManager::AddCustomSnippet(const CommandSnippet& snippet)
    {
        auto id = "custom_" + snippet.Name;
        transform(id.begin(), id.end(), id.begin(), [](unsigned char c) { return tolower(c); });

        // 检查是否已存在相同ID的片段
        auto existing = _snippets.find(id);
        if (existing != _snippets.end())
        {
            // 更新现有片段
            existing->second->Name = snippet.Name;
            existing->second->Description = snippet.Description;
            existing->second->Shell = snippet.Shell;
            existing->second->Command = snippet.Command;
            existing->second->Parameters = snippet.Parameters;
            existing->second->Tags = snippet.Tags;
            existing->second->Popularity = snippet.Popularity;
            existing->second->Dependencies = snippet.Dependencies;
            existing->second->Condition = snippet.Condition;
        }
        else
        {
            // 创建新片段
            auto newSnippet = make_shared<CommandSnippet>(snippet);
            newSnippet->Id = id;
            _snippets[id] = newSnippet;

            // 添加到标签索引
            for (const auto& tag : newSnippet->Tags)
            {
                _snippetsByTag[tag.first].push_back(newSnippet);
            }
        }

        // 保存到文件
        SaveSnippets();
    }

    shared_ptr<CommandSnippet> CommandSnippetManager::GetSnippetById(const string& id) const
    {
        auto it = _snippets.find(id);
        return it != _snippets.end() ? it->second : nullptr;
    }

    vector<shared_ptr<CommandSnippet>> CommandSnippetManager::GetSnippetsByTag(const string& tag) const
    {
        auto it = _snippetsByTag.find(tag);
        return it != _snippetsByTag.end() ? it->second : vector<shared_ptr<CommandSnippet>>();
    }

    vector<shared_ptr<CommandSnippet>> CommandSnippetManager::RecommendSnippets() const
    {
        vector<pair<double, shared_ptr<CommandSnippet>>> scoredSnippets;

        // 获取当前上下文
        auto currentDir = current_path();
        auto dirType = _contextAwareness->DetectWorkingDirectoryType(currentDir);
        auto envVars = _contextAwareness->GetEnvironmentVariables();
        auto runningProcesses = _contextAwareness->GetRunningProcesses();

        // 为每个片段计算匹配度
        for (const auto& [id, snippet] : _snippets)
        {
            // 检查条件是否满足
            if (snippet->Condition && !snippet->Condition())
            {
                continue;
            }

            double score = CalculateMatchScore(*snippet);
            scoredSnippets.emplace_back(score, snippet);
        }

        // 按匹配度排序
        sort(scoredSnippets.begin(), scoredSnippets.end(), [](const auto& a, const auto& b) {
            return a.first > b.first;
        });

        // 提取前20个推荐片段
        vector<shared_ptr<CommandSnippet>> recommendations;
        for (size_t i = 0; i < min(scoredSnippets.size(), static_cast<size_t>(20)); ++i)
        {
            recommendations.push_back(scoredSnippets[i].second);
        }

        return recommendations;
    }

    vector<shared_ptr<CommandSnippet>> CommandSnippetManager::RecommendSnippetsForCommand(const string& command) const
    {
        vector<pair<double, shared_ptr<CommandSnippet>>> scoredSnippets;
        string commandLower = command;
        transform(commandLower.begin(), commandLower.end(), commandLower.begin(), ::tolower);

        // 为每个片段计算与输入命令的匹配度
        for (const auto& [id, snippet] : _snippets)
        {
            // 检查条件是否满足
            if (snippet->Condition && !snippet->Condition())
            {
                continue;
            }

            double score = 0.0;

            // 检查命令是否包含片段的关键字
            string snippetCommandLower = snippet->Command;
            transform(snippetCommandLower.begin(), snippetCommandLower.end(), snippetCommandLower.begin(), ::tolower);

            if (snippetCommandLower.find(commandLower) != string::npos)
            {
                score += 0.5;
            }

            // 检查片段名称是否包含命令关键字
            string snippetNameLower = snippet->Name;
            transform(snippetNameLower.begin(), snippetNameLower.end(), snippetNameLower.begin(), ::tolower);

            if (snippetNameLower.find(commandLower) != string::npos)
            {
                score += 0.3;
            }

            // 检查标签是否包含命令关键字
            for (const auto& tag : snippet->Tags)
            {
                string tagLower = tag.first;
                transform(tagLower.begin(), tagLower.end(), tagLower.begin(), ::tolower);

                if (tagLower.find(commandLower) != string::npos)
                {
                    score += 0.2;
                    break;
                }
            }

            if (score > 0.0)
            {
                scoredSnippets.emplace_back(score, snippet);
            }
        }

        // 按匹配度排序
        sort(scoredSnippets.begin(), scoredSnippets.end(), [](const auto& a, const auto& b) {
            return a.first > b.first;
        });

        // 提取前10个推荐片段
        vector<shared_ptr<CommandSnippet>> recommendations;
        for (size_t i = 0; i < min(scoredSnippets.size(), static_cast<size_t>(10)); ++i)
        {
            recommendations.push_back(scoredSnippets[i].second);
        }

        return recommendations;
    }

    vector<OrchestratedCommand> CommandSnippetManager::OrchestrateSnippets(const vector<string>& snippetIds) const
    {
        vector<OrchestratedCommand> orchestratedCommands;

        // 获取所有片段
        for (const auto& id : snippetIds)
        {
            auto snippet = GetSnippetById(id);
            if (snippet)
            {
                OrchestratedCommand command;
                command.Id = snippet->Id;
                command.Name = snippet->Name;
                command.Command = snippet->Command;
                command.Dependencies = snippet->Dependencies;
                orchestratedCommands.push_back(command);
            }
        }

        // 解决冲突
        return ResolveConflicts(orchestratedCommands);
    }

    double CommandSnippetManager::PredictExecutionTime(const string& command) const
    {
        // 简单的执行时间预测模型
        // 基于命令长度和复杂度进行预测
        double baseTime = 0.1; // 基础时间（秒）
        double lengthFactor = static_cast<double>(command.length()) / 100.0; // 命令长度因子
        double complexityFactor = 1.0;

        // 检测命令中的复杂操作
        if (command.find("git") != string::npos && command.find("push") != string::npos)
        {
            complexityFactor *= 2.0; // Git推送更复杂
        }
        if (command.find("docker") != string::npos)
        {
            complexityFactor *= 1.5; // Docker命令更复杂
        }
        if (command.find("curl") != string::npos || command.find("wget") != string::npos)
        {
            complexityFactor *= 1.2; // 网络命令更复杂
        }

        return baseTime + lengthFactor + complexityFactor;
    }

    vector<string> CommandSnippetManager::SimulateExecution(const vector<OrchestratedCommand>& commands) const
    {
        vector<string> simulationResult;

        for (const auto& command : commands)
        {
            // 模拟命令执行
            string result = "执行命令: " + command.Command;
            simulationResult.push_back(result);

            // 模拟命令输出
            if (command.Command.find("flake8") != string::npos)
            {
                simulationResult.push_back("  ✓ 代码风格检查通过");
            }
            else if (command.Command.find("pytest") != string::npos)
            {
                simulationResult.push_back("  ✓ 所有测试通过");
            }
            else if (command.Command.find("git commit") != string::npos)
            {
                simulationResult.push_back("  ✓ 提交成功");
            }
            else
            {
                simulationResult.push_back("  ✓ 命令执行成功");
            }

            // 模拟延迟
            simulationResult.push_back("  ⏳ 等待命令完成...");
        }

        simulationResult.push_back("✅ 所有命令执行完成");
        return simulationResult;
    }

    void CommandSnippetManager::LoadBuiltInSnippets()
    {
        // 添加Python项目相关片段
        auto pythonFlake8 = make_shared<CommandSnippet>();
        pythonFlake8->Id = "built-in_python_flake8";
        pythonFlake8->Name = "Python代码风格检查";
        pythonFlake8->Description = "使用flake8检查Python代码风格";
        pythonFlake8->Shell = "all";
        pythonFlake8->Command = "flake8 .";
        pythonFlake8->Parameters = {};
        pythonFlake8->Tags = { {"python", ""}, {"lint", ""} };
        pythonFlake8->Popularity = 90;
        pythonFlake8->Dependencies = {};
        pythonFlake8->Condition = [this]() {
            return _contextAwareness->IsPythonProject(current_path());
        };
        _snippets[pythonFlake8->Id] = pythonFlake8;
        _snippetsByTag["python"].push_back(pythonFlake8);
        _snippetsByTag["lint"].push_back(pythonFlake8);

        auto pythonPytest = make_shared<CommandSnippet>();
        pythonPytest->Id = "built-in_python_pytest";
        pythonPytest->Name = "Python单元测试";
        pythonPytest->Description = "使用pytest运行Python单元测试";
        pythonPytest->Shell = "all";
        pythonPytest->Command = "pytest";
        pythonPytest->Parameters = {};
        pythonPytest->Tags = { {"python", ""}, {"test", ""} };
        pythonPytest->Popularity = 95;
        pythonPytest->Dependencies = {};
        pythonPytest->Condition = [this]() {
            return _contextAwareness->IsPythonProject(current_path());
        };
        _snippets[pythonPytest->Id] = pythonPytest;
        _snippetsByTag["python"].push_back(pythonPytest);
        _snippetsByTag["test"].push_back(pythonPytest);

        auto pythonVersionBump = make_shared<CommandSnippet>();
        pythonVersionBump->Id = "built-in_python_version_bump";
        pythonVersionBump->Name = "Python版本号递增";
        pythonVersionBump->Description = "递增Python项目的版本号";
        pythonVersionBump->Shell = "all";
        pythonVersionBump->Command = "bumpversion patch";
        pythonVersionBump->Parameters = {};
        pythonVersionBump->Tags = { {"python", ""}, {"version", ""} };
        pythonVersionBump->Popularity = 75;
        pythonVersionBump->Dependencies = {};
        pythonVersionBump->Condition = [this]() {
            return _contextAwareness->IsPythonProject(current_path()) && exists(current_path() / ".bumpversion.cfg");
        };
        _snippets[pythonVersionBump->Id] = pythonVersionBump;
        _snippetsByTag["python"].push_back(pythonVersionBump);
        _snippetsByTag["version"].push_back(pythonVersionBump);

        // 添加Git相关片段
        auto gitCommit = make_shared<CommandSnippet>();
        gitCommit->Id = "built-in_git_commit";
        gitCommit->Name = "Git提交";
        gitCommit->Description = "提交Git更改";
        gitCommit->Shell = "all";
        gitCommit->Command = "git commit -m \"{message}\"";
        gitCommit->Parameters = {
            {"message", "提交信息", "", true}
        };
        gitCommit->Tags = { {"git", ""}, {"commit", ""} };
        gitCommit->Popularity = 98;
        gitCommit->Dependencies = {};
        gitCommit->Condition = [this]() {
            return _contextAwareness->IsGitRepository(current_path());
        };
        _snippets[gitCommit->Id] = gitCommit;
        _snippetsByTag["git"].push_back(gitCommit);
        _snippetsByTag["commit"].push_back(gitCommit);

        auto gitPush = make_shared<CommandSnippet>();
        gitPush->Id = "built-in_git_push";
        gitPush->Name = "Git推送";
        gitPush->Description = "推送Git更改到远程仓库";
        gitPush->Shell = "all";
        gitPush->Command = "git push";
        gitPush->Parameters = {};
        gitPush->Tags = { {"git", ""}, {"push", ""} };
        gitPush->Popularity = 92;
        gitPush->Dependencies = {};
        gitPush->Condition = [this]() {
            return _contextAwareness->IsGitRepository(current_path());
        };
        _snippets[gitPush->Id] = gitPush;
        _snippetsByTag["git"].push_back(gitPush);
        _snippetsByTag["push"].push_back(gitPush);
    }

    void CommandSnippetManager::LoadCustomSnippets()
    {
        // 检查文件是否存在
        if (!exists(_customSnippetsFile))
        {
            return;
        }

        // 加载JSON文件
        ifstream file(_customSnippetsFile);
        if (!file.is_open())
        {
            return;
        }

        Json::Value customSnippets;
        file >> customSnippets;
        file.close();

        // 解析每个片段
        for (const auto& snippetJson : customSnippets)
        {
            auto snippet = make_shared<CommandSnippet>();
            snippet->Id = snippetJson["id"].asString();
            snippet->Name = snippetJson["name"].asString();
            snippet->Description = snippetJson["description"].asString();
            snippet->Shell = snippetJson["shell"].asString();
            snippet->Command = snippetJson["command"].asString();
            snippet->Popularity = snippetJson["popularity"].asInt();

            // 解析参数
            if (snippetJson.isMember("parameters"))
            {
                for (const auto& paramJson : snippetJson["parameters"])
                {
                    CommandSnippetParameter param;
                    param.Name = paramJson["name"].asString();
                    param.Description = paramJson["description"].asString();
                    param.DefaultValue = paramJson["defaultValue"].asString();
                    param.Required = paramJson["required"].asBool();
                    snippet->Parameters.push_back(param);
                }
            }

            // 解析标签
            if (snippetJson.isMember("tags"))
            {
                for (const auto& tagJson : snippetJson["tags"])
                {
                    snippet->Tags[tagJson.asString()] = "";
                }
            }

            // 解析依赖
            if (snippetJson.isMember("dependencies"))
            {
                for (const auto& depJson : snippetJson["dependencies"])
                {
                    snippet->Dependencies.push_back(depJson.asString());
                }
            }

            // 添加到片段集合
            _snippets[snippet->Id] = snippet;

            // 添加到标签索引
            for (const auto& tag : snippet->Tags)
            {
                _snippetsByTag[tag.first].push_back(snippet);
            }
        }
    }

    double CommandSnippetManager::CalculateMatchScore(const CommandSnippet& snippet) const
    {
        double score = 0.0;

        // 获取当前上下文
        auto currentDir = current_path();
        auto dirType = _contextAwareness->DetectWorkingDirectoryType(currentDir);
        auto envVars = _contextAwareness->GetEnvironmentVariables();
        auto runningProcesses = _contextAwareness->GetRunningProcesses();

        // 目录类型匹配
        if (snippet.Tags.find(dirType) != snippet.Tags.end())
        {
            score += 0.4;
        }

        // 检查是否满足条件
        if (snippet.Condition && snippet.Condition())
        {
            score += 0.3;
        }

        // 热度权重
        score += (static_cast<double>(snippet.Popularity) / 100.0) * 0.2;

        // 检查依赖是否满足
        bool dependenciesSatisfied = true;
        for (const auto& dep : snippet.Dependencies)
        {
            if (envVars.find(dep) == envVars.end())
            {
                dependenciesSatisfied = false;
                break;
            }
        }

        if (dependenciesSatisfied)
        {
            score += 0.1;
        }

        return score;
    }

    vector<OrchestratedCommand> CommandSnippetManager::ResolveConflicts(const vector<OrchestratedCommand>& commands) const
    {
        vector<OrchestratedCommand> resolvedCommands;
        unordered_map<string, OrchestratedCommand> commandMap;

        // 简单的冲突解决策略：保留最后出现的命令
        for (const auto& command : commands)
        {
            commandMap[command.Id] = command;
        }

        // 转换为向量
        for (const auto& [id, command] : commandMap)
        {
            resolvedCommands.push_back(command);
        }

        // 按依赖关系排序
        sort(resolvedCommands.begin(), resolvedCommands.end(), [](const auto& a, const auto& b) {
            // 如果a依赖于b，则b应该在a之前
            for (const auto& dep : a.Dependencies)
            {
                if (dep == b.Id)
                {
                    return false;
                }
            }
            // 如果b依赖于a，则a应该在b之前
            for (const auto& dep : b.Dependencies)
            {
                if (dep == a.Id)
                {
                    return true;
                }
            }
            // 否则保持原顺序
            return false;
        });

        return resolvedCommands;
    }

    string CommandSnippetManager::ReplaceParameters(const CommandSnippet& snippet, const unordered_map<string, string>& parameters) const
    {
        string command = snippet.Command;

        for (const auto& param : snippet.Parameters)
        {
            string placeholder = "{" + param.Name + "}";
            size_t pos = 0;

            while ((pos = command.find(placeholder, pos)) != string::npos)
            {
                auto it = parameters.find(param.Name);
                if (it != parameters.end())
                {
                    command.replace(pos, placeholder.length(), it->second);
                }
                else if (!param.DefaultValue.empty())
                {
                    command.replace(pos, placeholder.length(), param.DefaultValue);
                }
                else
                {
                    // 如果参数是必须的但没有提供值，抛出异常
                    if (param.Required)
                    {
                        throw runtime_error("缺少必填参数: " + param.Name);
                    }
                    // 否则删除占位符
                    command.replace(pos, placeholder.length(), "");
                }
                pos += placeholder.length();
            }
        }

        return command;
    }
}