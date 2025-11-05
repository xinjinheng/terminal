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
#include <deque>

using namespace winrt;
using namespace Microsoft::Terminal::Collaboration;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::UI;

namespace winrt::Microsoft::Terminal::Collaboration::implementation
{
    struct CollaborationSessionImpl : implements<CollaborationSessionImpl, CollaborationSession>
    {
        CollaborationSessionImpl(hstring const& sessionId, hstring const& sessionName, hstring const& creatorId);
        ~CollaborationSessionImpl();

        // 公共接口实现
        hstring SessionId();
        hstring SessionName();
        void SessionName(hstring const& value);
        hstring CreatorId();
        DateTime CreationTime();
        IVectorView<CollaborationUser> Users();
        IVectorView<CollaborationActionRecord> ActionHistory();

        IAsyncOperation<bool> InviteUserAsync(hstring const& userId, CollaborationPermissionLevel permissionLevel);
        void RemoveUser(hstring const& userId);
        void UpdateUserPermission(hstring const& userId, CollaborationPermissionLevel permissionLevel);
        IAsyncOperation<bool> SendCommandInputAsync(hstring const& commandText);
        void AddOutputAnnotation(uint64_t outputLine, hstring const& annotationText, Color color);
        void Dispose();

        // 事件
        event_token UserJoined(TypedEventHandler<CollaborationSession, CollaborationUser> const& handler);
        void UserJoined(event_token const& token) noexcept;

        event_token UserLeft(TypedEventHandler<CollaborationSession, hstring> const& handler);
        void UserLeft(event_token const& token) noexcept;

        event_token UserPermissionChanged(TypedEventHandler<CollaborationSession, IMapView<hstring, CollaborationPermissionLevel>> const& handler);
        void UserPermissionChanged(event_token const& token) noexcept;

        event_token CommandInputReceived(TypedEventHandler<CollaborationSession, CommandInputActionRecord> const& handler);
        void CommandInputReceived(event_token const& token) noexcept;

        event_token OutputAnnotationAdded(TypedEventHandler<CollaborationSession, OutputAnnotationActionRecord> const& handler);
        void OutputAnnotationAdded(event_token const& token) noexcept;

    private:
        // 会话基本信息
        hstring _sessionId;
        hstring _sessionName;
        hstring _creatorId;
        DateTime _creationTime;

        // 用户列表
        std::unordered_map<hstring, CollaborationUser> _users;

        // 操作历史记录
        std::deque<CollaborationActionRecord> _actionHistory;
        static constexpr size_t MAX_HISTORY_SIZE = 1000;

        // 互斥锁，保护共享数据
        std::recursive_mutex _mutex;

        // 添加操作记录的辅助函数
        void _addActionRecord(CollaborationActionRecord const& record);

        // 检查用户是否存在的辅助函数
        bool _userExists(hstring const& userId) const;

        // 生成默认用户颜色的辅助函数
        Color _generateDefaultColor() const;
    };
}