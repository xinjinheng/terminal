#include "pch.h"
#include "ContextAwareness.h"
#include <Windows.h>
#include <tlhelp32.h>
#include <ShlObj.h>
#include <filesystem>
#include <vector>
#include <unordered_map>
#include <string>
#include <algorithm>

using namespace std;
using namespace std::filesystem;

namespace winrt::TerminalApp::implementation
{
    ContextAwareness::ContextAwareness()
    {
        Initialize();
    }

    ContextAwareness::~ContextAwareness()
    {
    }

    void ContextAwareness::Initialize()
    {
        RefreshContext();
    }

    string ContextAwareness::DetectWorkingDirectoryType(const path& directory)
    {
        if (directory != _cachedWorkingDirectory)
        {
            RefreshContext();
        }

        if (!_cachedDirectoryType.empty())
        {
            return _cachedDirectoryType;
        }

        // 检测是否为Python项目
        if (IsPythonProject(directory))
        {
            _cachedDirectoryType = "python";
            return _cachedDirectoryType;
        }

        // 检测是否为Node.js项目
        if (IsNodeJsProject(directory))
        {
            _cachedDirectoryType = "nodejs";
            return _cachedDirectoryType;
        }

        // 检测是否为.NET项目
        if (IsDotNetProject(directory))
        {
            _cachedDirectoryType = "dotnet";
            return _cachedDirectoryType;
        }

        // 检测是否为Git仓库
        if (IsGitRepository(directory))
        {
            _cachedDirectoryType = "git";
            return _cachedDirectoryType;
        }

        // 默认返回普通目录类型
        _cachedDirectoryType = "general";
        return _cachedDirectoryType;
    }

    unordered_map<string, string> ContextAwareness::GetEnvironmentVariables()
    {
        if (_cachedEnvironmentVariables.empty())
        {
            RefreshContext();
        }

        return _cachedEnvironmentVariables;
    }

    vector<string> ContextAwareness::GetRunningProcesses()
    {
        if (_cachedRunningProcesses.empty())
        {
            RefreshContext();
        }

        return _cachedRunningProcesses;
    }

    bool ContextAwareness::IsPythonProject(const path& directory)
    {
        // 检测是否存在requirements.txt或setup.py文件
        if (exists(directory / "requirements.txt") || exists(directory / "setup.py"))
        {
            return true;
        }

        // 检测是否存在Python虚拟环境目录
        for (const auto& entry : directory_iterator(directory))
        {
            if (entry.is_directory() && (entry.path().filename() == "venv" || entry.path().filename() == ".venv"))
            {
                return true;
            }
        }

        return false;
    }

    bool ContextAwareness::IsGitRepository(const path& directory)
    {
        // 检测是否存在.git目录
        return exists(directory / ".git");
    }

    bool ContextAwareness::IsNodeJsProject(const path& directory)
    {
        // 检测是否存在package.json文件
        return exists(directory / "package.json");
    }

    bool ContextAwareness::IsDotNetProject(const path& directory)
    {
        // 检测是否存在.csproj或.vbproj文件
        for (const auto& entry : directory_iterator(directory))
        {
            if (entry.is_regular_file() && 
                (entry.path().extension() == ".csproj" || entry.path().extension() == ".vbproj"))
            {
                return true;
            }
        }

        return false;
    }

    void ContextAwareness::RefreshContext()
    {
        // 获取当前工作目录
        char currentDir[MAX_PATH];
        if (GetCurrentDirectoryA(MAX_PATH, currentDir))
        {
            _cachedWorkingDirectory = currentDir;
        }
        else
        {
            _cachedWorkingDirectory = "";
        }

        // 刷新环境变量
        _cachedEnvironmentVariables.clear();
        LPWCH envVars = GetEnvironmentStringsW();
        if (envVars != nullptr)
        {
            LPWCH current = envVars;
            while (*current != L'\0')
            {
                wstring envVar(current);
                size_t equalPos = envVar.find(L'=');
                if (equalPos != wstring::npos)
                {
                    wstring key = envVar.substr(0, equalPos);
                    wstring value = envVar.substr(equalPos + 1);
                    _cachedEnvironmentVariables[to_string(key)] = to_string(value);
                }
                current += envVar.length() + 1;
            }
            FreeEnvironmentStringsW(envVars);
        }

        // 刷新运行进程
        _cachedRunningProcesses.clear();
        HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hSnapshot != INVALID_HANDLE_VALUE)
        {
            PROCESSENTRY32 pe;
            pe.dwSize = sizeof(PROCESSENTRY32);
            if (Process32First(hSnapshot, &pe))
            {
                do
                {
                    _cachedRunningProcesses.push_back(string(pe.szExeFile));
                } while (Process32Next(hSnapshot, &pe));
            }
            CloseHandle(hSnapshot);
        }

        // 清空目录类型缓存
        _cachedDirectoryType = "";
    }
}

// 辅助函数：将wstring转换为string
string to_string(const wstring& ws)
{
    if (ws.empty())
    {
        return "";
    }
    int size_needed = WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), NULL, 0, NULL, NULL);
    string s(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, ws.c_str(), (int)ws.size(), &s[0], size_needed, NULL, NULL);
    return s;
}