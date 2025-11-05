// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#pragma once

#include "winrt/Microsoft.Terminal.Collaboration.h"
#include "winrt/Windows.Foundation.h"
#include "winrt/Windows.Foundation.Collections.h"
#include "winrt/Windows.UI.h"

#include <unordered_map>
#include <mutex>
#include <string>
#include <vector>

using namespace winrt;
using namespace Microsoft::Terminal::Collaboration;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::UI;

namespace winrt::Microsoft::Terminal::Collaboration::implementation
{
    // 前向声明
    struct CollaborationSessionImpl;

    struct CollaborationManagerImpl : implements<CollaborationManagerImpl, CollaborationManager>
    {
        CollaborationManagerImpl();
        ~CollaborationManagerImpl();

        // 公共接口实现
        IAsyncOperation<CollaborationSession> CreateSessionAsync(hstring const& sessionName);
        IAsyncOperation<CollaborationSession> JoinSessionAsync(hstring const& sessionId);
        void LeaveCurrentSession();

        CollaborationUser CurrentUser();
        CollaborationSession CurrentSession();

        // 事件
        event_token SessionCreated(TypedEventHandler<CollaborationManager, CollaborationSession> const& handler);
        void SessionCreated(event_token const& token) noexcept;

        event_token SessionJoined(TypedEventHandler<CollaborationManager, CollaborationSession> const& handler);
        void SessionJoined(event_token const& token) noexcept;

        event_token SessionLeft(TypedEventHandler<CollaborationManager, hstring> const& handler);
        void SessionLeft(event_token const& token) noexcept;

    private:
        // 当前用户信息
        CollaborationUser _currentUser;
        
        // 当前会话
        com_ptr<CollaborationSessionImpl> _currentSession;
        
        // 会话列表
        std::unordered_map<hstring, com_ptr<CollaborationSessionImpl>> _sessions;
        
        // 互斥锁，保护共享数据
        std::recursive_mutex _mutex;

        // 生成唯一ID的辅助函数
        hstring _generateUniqueId() const;
    };
}