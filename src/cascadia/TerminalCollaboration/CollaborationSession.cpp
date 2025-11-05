// Copyright (c) Microsoft Corporation.
// Licensed under the MIT license.

#include "pch.h"
#include "CollaborationSession.h"
#include "winrt/Microsoft.Terminal.Collaboration.h"
#include "winrt/Windows.Foundation.h"
#include "winrt/Windows.Foundation.Collections.h"
#include "winrt/Windows.UI.h"

#include <random>
#include <algorithm>

using namespace winrt;
using namespace Microsoft::Terminal::Collaboration;
using namespace Microsoft::Terminal::Collaboration::implementation;
using namespace Windows::Foundation;
using namespace Windows::Foundation::Collections;
using namespace Windows::UI;

CollaborationSessionImpl::CollaborationSessionImpl(hstring const& sessionId, hstring const& sessionName, hstring const& creatorId)
    : _sessionId(sessionId),
      _sessionName(sessionName),
      _creatorId(creatorId),
      _creationTime(clock::now())
{
    // 初始化操作历史记录
    _actionHistory.clear();
}

CollaborationSessionImpl::~CollaborationSessionImpl()
{
    // 清理资源
    Dispose();
}

hstring CollaborationSessionImpl::SessionId()
{
    return _sessionId;
}

hstring CollaborationSessionImpl::SessionName()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    return _sessionName;
}

void CollaborationSessionImpl::SessionName(hstring const& value)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    _sessionName = value;
}

hstring CollaborationSessionImpl::CreatorId()
{
    return _creatorId;
}

DateTime CollaborationSessionImpl::CreationTime()
{
    return _creationTime;
}

IVectorView<CollaborationUser> CollaborationSessionImpl::Users()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    std::vector<CollaborationUser> users;
    for (auto const& pair : _users)
    {
        users.push_back(pair.second);
    }
    
    return winrt::single_threaded_vector(std::move(users)).GetView();
}

IVectorView<CollaborationActionRecord> CollaborationSessionImpl::ActionHistory()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    std::vector<CollaborationActionRecord> history(_actionHistory.begin(), _actionHistory.end());
    return winrt::single_threaded_vector(std::move(history)).GetView();
}

IAsyncOperation<bool> CollaborationSessionImpl::InviteUserAsync(hstring const& userId, CollaborationPermissionLevel permissionLevel)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 检查用户是否已存在
    if (_userExists(userId))
    {
        co_await resume_background();
        co_return false;
    }
    
    // 创建新用户
    Color color = _generateDefaultColor();
    CollaborationUser user = make<CollaborationUser>(userId, L"User " + userId, permissionLevel);
    user.Color(color);
    
    // 添加到用户列表
    _users[userId] = user;
    
    // 添加操作记录
    UserJoinActionRecord joinRecord(userId, clock::now());
    _addActionRecord(joinRecord);
    
    // 触发用户加入事件
    UserJoined(*this, user);
    
    co_return true;
}

void CollaborationSessionImpl::RemoveUser(hstring const& userId)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 检查用户是否存在
    if (!_userExists(userId))
    {
        return;
    }
    
    // 从用户列表移除
    _users.erase(userId);
    
    // 添加操作记录
    UserLeaveActionRecord leaveRecord(userId, clock::now());
    _addActionRecord(leaveRecord);
    
    // 触发用户离开事件
    UserLeft(*this, userId);
}

void CollaborationSessionImpl::UpdateUserPermission(hstring const& userId, CollaborationPermissionLevel permissionLevel)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 检查用户是否存在
    auto it = _users.find(userId);
    if (it == _users.end())
    {
        return;
    }
    
    // 保存旧的权限级别
    CollaborationPermissionLevel oldPermission = it->second.PermissionLevel();
    
    // 如果权限没有变化，不执行任何操作
    if (oldPermission == permissionLevel)
    {
        return;
    }
    
    // 更新权限
    it->second.PermissionLevel(permissionLevel);
    
    // 添加操作记录
    PermissionChangeActionRecord permissionRecord(userId, clock::now(), oldPermission, permissionLevel);
    _addActionRecord(permissionRecord);
    
    // 触发用户权限变更事件
    auto permissionChanges = single_threaded_map<hstring, CollaborationPermissionLevel>();
    permissionChanges.Insert(userId, permissionLevel);
    UserPermissionChanged(*this, permissionChanges.GetView());
}

IAsyncOperation<bool> CollaborationSessionImpl::SendCommandInputAsync(hstring const& commandText)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 添加操作记录
    CommandInputActionRecord commandRecord(_currentUser.UserId(), clock::now(), commandText);
    _addActionRecord(commandRecord);
    
    // 触发命令输入事件
    CommandInputReceived(*this, commandRecord);
    
    co_return true;
}

void CollaborationSessionImpl::AddOutputAnnotation(uint64_t outputLine, hstring const& annotationText, Color color)
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 添加操作记录
    OutputAnnotationActionRecord annotationRecord(_currentUser.UserId(), clock::now(), outputLine, annotationText, color);
    _addActionRecord(annotationRecord);
    
    // 触发输出标注事件
    OutputAnnotationAdded(*this, annotationRecord);
}

void CollaborationSessionImpl::Dispose()
{
    std::lock_guard<std::recursive_mutex> lock(_mutex);
    
    // 清理用户列表
    _users.clear();
    
    // 清理操作历史记录
    _actionHistory.clear();
}

event_token CollaborationSessionImpl::UserJoined(TypedEventHandler<CollaborationSession, CollaborationUser> const& handler)
{
    return _userJoined.add(handler);
}

void CollaborationSessionImpl::UserJoined(event_token const& token) noexcept
{
    _userJoined.remove(token);
}

event_token CollaborationSessionImpl::UserLeft(TypedEventHandler<CollaborationSession, hstring> const& handler)
{
    return _userLeft.add(handler);
}

void CollaborationSessionImpl::UserLeft(event_token const& token) noexcept
{
    _userLeft.remove(token);
}

event_token CollaborationSessionImpl::UserPermissionChanged(TypedEventHandler<CollaborationSession, IMapView<hstring, CollaborationPermissionLevel>> const& handler)
{
    return _userPermissionChanged.add(handler);
}

void CollaborationSessionImpl::UserPermissionChanged(event_token const& token) noexcept
{
    _userPermissionChanged.remove(token);
}

event_token CollaborationSessionImpl::CommandInputReceived(TypedEventHandler<CollaborationSession, CommandInputActionRecord> const& handler)
{
    return _commandInputReceived.add(handler);
}

void CollaborationSessionImpl::CommandInputReceived(event_token const& token) noexcept
{
    _commandInputReceived.remove(token);
}

event_token CollaborationSessionImpl::OutputAnnotationAdded(TypedEventHandler<CollaborationSession, OutputAnnotationActionRecord> const& handler)
{
    return _outputAnnotationAdded.add(handler);
}

void CollaborationSessionImpl::OutputAnnotationAdded(event_token const& token) noexcept
{
    _outputAnnotationAdded.remove(token);
}

void CollaborationSessionImpl::_addActionRecord(CollaborationActionRecord const& record)
{
    // 确保历史记录不超过最大限制
    if (_actionHistory.size() >= MAX_HISTORY_SIZE)
    {
        _actionHistory.pop_front();
    }
    
    _actionHistory.push_back(record);
}

bool CollaborationSessionImpl::_userExists(hstring const& userId) const
{
    return _users.find(userId) != _users.end();
}

Color CollaborationSessionImpl::_generateDefaultColor() const
{
    // 生成随机颜色
    std::random_device rd;
    std::mt19937 gen(rd());
    std::uniform_int_distribution<uint8_t> dis(0, 255);
    
    // 避免生成太暗的颜色
    uint8_t r = dis(gen);
    uint8_t g = dis(gen);
    uint8_t b = dis(gen);
    
    // 确保颜色亮度足够
    while ((r * 0.299 + g * 0.587 + b * 0.114) < 128)
    {
        r = dis(gen);
        g = dis(gen);
        b = dis(gen);
    }
    
    return ColorHelper::FromArgb(255, r, g, b);
}