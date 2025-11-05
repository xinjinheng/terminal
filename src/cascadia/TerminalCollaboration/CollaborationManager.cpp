// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "CollaborationManager.h"
#include "CollaborationSession.h"
#include "winrt/Microsoft.Terminal.Collaboration.h"
#include "winrt/Windows.Foundation.h"
#include "winrt/Windows.Foundation.Collections.h"
#include "winrt/Windows.UI.h"

#include <guiddef.h>
#include <objbase.h>
#include <sstream>

using namespace winrt;
using namespace Microsoft::Terminal::Collaboration;
using namespace Microsoft::Terminal::Collaboration::implementation;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::UI;

CollaborationManagerImpl::CollaborationManagerImpl()
{
    // 初始化当前用户信息
    // 在实际应用中，这里应该从用户管理系统获取当前用户
    _currentUser = make<CollaborationUser>(L"current_user_id", L"Current User", CollaborationPermissionLevel::FullControl);
}

CollaborationManagerImpl::~CollaborationManagerImpl()
{
    // 离开当前会话
    LeaveCurrentSession();
}

IAsyncOperation<CollaborationSession> CollaborationManagerImpl::CreateSessionAsync(hstring const& sessionName)
{
    // 生成唯一会话ID
    hstring sessionId = _generateUniqueId();
    
    // 创建会话
    auto session = make<CollaborationSessionImpl>(sessionId, sessionName, _currentUser.UserId());
    
    // 添加到会话列表
    { 
        std::lock_guard<std::recursive_mutex> lock(_mutex);
        _sessions[sessionId] = session;
    }
    
    // 设置为当前会话
    _currentSession = session;
    
    // 触发会话创建事件
    SessionCreated(*this, session);
    
    co_return session;
}

IAsyncOperation<CollaborationSession> CollaborationManagerImpl::JoinSessionAsync(hstring const& sessionId)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 查找会话
    auto it = _sessions.find(sessionId);
    if (it == _sessions.end())
    {
        // 会话不存在，抛出异常
        co_await resume_background();
        throw hresult_not_found(L"Session not found");
    }
    
    // 设置为当前会话
    _currentSession = it->second;
    
    // 触发会话加入事件
    SessionJoined(*this, _currentSession);
    
    co_return _currentSession;
}

void CollaborationManagerImpl::LeaveCurrentSession()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    if (_currentSession)
    {
        hstring sessionId = _currentSession->SessionId();
        
        // 销毁会话
        _currentSession->Dispose();
        _currentSession = nullptr;
        
        // 触发会话离开事件
        SessionLeft(*this, sessionId);
    }
}

CollaborationUser CollaborationManagerImpl::CurrentUser()
{
    return _currentUser;
}

CollaborationSession CollaborationManagerImpl::CurrentSession()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return _currentSession ? *_currentSession : nullptr;
}

event_token CollaborationManagerImpl::SessionCreated(TypedEventHandler<CollaborationManager, CollaborationSession> const& handler)
{
    return _sessionCreated.add(handler);
}

void CollaborationManagerImpl::SessionCreated(event_token const& token) noexcept
{
    _sessionCreated.remove(token);
}

event_token CollaborationManagerImpl::SessionJoined(TypedEventHandler<CollaborationManager, CollaborationSession> const& handler)
{
    return _sessionJoined.add(handler);
}

void CollaborationManagerImpl::SessionJoined(event_token const& token) noexcept
{
    _sessionJoined.remove(token);
}

event_token CollaborationManagerImpl::SessionLeft(TypedEventHandler<CollaborationManager, hstring> const& handler)
{
    return _sessionLeft.add(handler);
}

void CollaborationManagerImpl::SessionLeft(event_token const& token) noexcept
{
    _sessionLeft.remove(token);
}

hstring CollaborationManagerImpl::_generateUniqueId() const
{
    GUID guid;
    CoCreateGuid(&guid);
    
    wchar_t guidString[64];
    StringFromGUID2(guid, guidString, sizeof(guidString) / sizeof(wchar_t));
    
    return hstring(guidString);
}