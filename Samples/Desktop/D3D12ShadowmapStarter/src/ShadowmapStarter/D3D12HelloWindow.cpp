//*********************************************************
//
// Copyright (c) Microsoft. All rights reserved.
// This code is licensed under the MIT License (MIT).
// THIS CODE IS PROVIDED *AS IS* WITHOUT WARRANTY OF
// ANY KIND, EITHER EXPRESS OR IMPLIED, INCLUDING ANY
// IMPLIED WARRANTIES OF FITNESS FOR A PARTICULAR
// PURPOSE, MERCHANTABILITY, OR NON-INFRINGEMENT.
//
//*********************************************************

#include "stdafx.h"
#include "D3D12HelloWindow.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

// NOTE:
// Keep this sample on system D3D12 runtime to avoid Agility SDK bootstrap failures
// on machines where local ".\\D3D12\\d3d12core.dll" is not deployed.

namespace
{
    template<typename T>
    T ClampValue(T value, T low, T high)
    {
        if (value < low)
        {
            return low;
        }

        if (value > high)
        {
            return high;
        }

        return value;
    }

    std::wstring Trim(const std::wstring& value)
    {
        const size_t first = value.find_first_not_of(L" \t\r\n");
        if (first == std::wstring::npos)
        {
            return L"";
        }

        const size_t last = value.find_last_not_of(L" \t\r\n");
        return value.substr(first, last - first + 1);
    }

    bool ParseBool(const std::wstring& value, bool* outBool)
    {
        if (!outBool)
        {
            return false;
        }

        if (_wcsicmp(value.c_str(), L"true") == 0 || value == L"1")
        {
            *outBool = true;
            return true;
        }

        if (_wcsicmp(value.c_str(), L"false") == 0 || value == L"0")
        {
            *outBool = false;
            return true;
        }

        return false;
    }

    bool ParseFloat(const std::wstring& value, float* outValue)
    {
        if (!outValue)
        {
            return false;
        }

        std::wistringstream stream(value);
        stream >> *outValue;
        return !stream.fail();
    }

    bool ParseInt(const std::wstring& value, int* outValue)
    {
        if (!outValue)
        {
            return false;
        }

        std::wistringstream stream(value);
        stream >> *outValue;
        return !stream.fail();
    }

    bool ParseFloat3(const std::wstring& value, XMFLOAT3* outValue)
    {
        if (!outValue)
        {
            return false;
        }

        std::wistringstream stream(value);
        stream >> outValue->x >> outValue->y >> outValue->z;
        return !stream.fail();
    }

    constexpr float kDefaultShadowBias = 0.0015f;
    constexpr float kDefaultShadowStrength = 1.0f;
    constexpr int kDefaultPcfRadius = 1;
    constexpr float kDefaultDepthMin = 0.2f;
    constexpr float kDefaultDepthMax = 1.0f;
    constexpr float kShadowPreviewSize = 0.30f;

    constexpr float kShadowBiasStep = 0.0002f;
    constexpr float kShadowStrengthStep = 0.05f;
    constexpr int kPcfRadiusStep = 1;
    constexpr int kPcfRadiusMin = 0;
    constexpr int kPcfRadiusMax = 4;
    constexpr float kDepthStep = 0.02f;
    constexpr float kDepthMinBound = 0.0f;
    constexpr float kDepthMaxBound = 1.0f;
    constexpr float kDepthRangeMinSpan = 0.01f;

    constexpr float kShadowBiasMin = 0.0001f;
    constexpr float kShadowBiasMax = 0.02f;
    constexpr float kShadowStrengthMin = 0.0f;
    constexpr float kShadowStrengthMax = 2.0f;

    constexpr XMFLOAT3 kDefaultCameraPosition = XMFLOAT3(2.5f, 2.0f, -4.0f);
    constexpr XMFLOAT3 kDefaultCameraTarget = XMFLOAT3(0.0f, 0.3f, 0.0f);
    constexpr XMFLOAT3 kDefaultLightDirection = XMFLOAT3(-0.6f, -1.0f, -0.4f);
    constexpr XMFLOAT3 kDefaultAmbientColor = XMFLOAT3(0.20f, 0.20f, 0.23f);
    constexpr XMFLOAT3 kDefaultMaterialBaseColor = XMFLOAT3(0.80f, 0.77f, 0.70f);
    constexpr float kLightOrbitAmplitude = 0.45f;
    constexpr float kDefaultMoveSpeed = 5.0f;
    constexpr float kDefaultShiftMultiplier = 3.0f;
    constexpr float kDefaultMouseSensitivity = 0.08f;
    constexpr float kPitchLimitDeg = 89.0f;
    constexpr float kMoveSpeedMin = 0.1f;
    constexpr float kMoveSpeedMax = 100.0f;
    constexpr float kMouseSensitivityMin = 0.01f;
    constexpr float kMouseSensitivityMax = 1.0f;
    constexpr float kSpeedAdjustStep = 0.5f;

    constexpr UINT kOccCityVertexDataOffset = 524288;
    constexpr UINT kOccCityVertexDataSize = 820248;
    constexpr UINT kOccCityIndexDataOffset = 1344536;
    constexpr UINT kOccCityIndexDataSize = 74568;
    constexpr UINT kOccCityVertexStride = 44;

    bool FileExists(const std::wstring& path)
    {
        const DWORD attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && ((attributes & FILE_ATTRIBUTE_DIRECTORY) == 0);
    }

    std::wstring GetParentPath(const std::wstring& path)
    {
        const size_t slash = path.find_last_of(L"\\/");
        if (slash == std::wstring::npos)
        {
            return L"";
        }

        return path.substr(0, slash);
    }

    std::wstring JoinPath(const std::wstring& left, const std::wstring& right)
    {
        if (left.empty())
        {
            return right;
        }

        if (left.back() == L'\\' || left.back() == L'/')
        {
            return left + right;
        }

        return left + L"\\" + right;
    }

    bool ResolveOccCityPath(std::wstring* outPath)
    {
        if (outPath == nullptr)
        {
            return false;
        }

        WCHAR modulePath[MAX_PATH] = {};
        if (GetModuleFileNameW(nullptr, modulePath, _countof(modulePath)) == 0)
        {
            return false;
        }

        std::wstring cursor = GetParentPath(modulePath);
        for (UINT i = 0; i < 10 && !cursor.empty(); ++i)
        {
            const std::wstring directCandidate = JoinPath(cursor, L"D3D12Bundles\\src\\occcity.bin");
            if (FileExists(directCandidate))
            {
                *outPath = directCandidate;
                return true;
            }

            const std::wstring repoCandidate = JoinPath(cursor, L"Samples\\Desktop\\D3D12Bundles\\src\\occcity.bin");
            if (FileExists(repoCandidate))
            {
                *outPath = repoCandidate;
                return true;
            }

            cursor = GetParentPath(cursor);
        }

        return false;
    }
}

D3D12HelloWindow::D3D12HelloWindow(UINT width, UINT height, std::wstring name) :
    DXSample(width, height, name),
    m_viewport(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height)),
    m_scissorRect(0, 0, static_cast<LONG>(width), static_cast<LONG>(height)),
    m_shadowViewport(0.0f, 0.0f, static_cast<float>(ShadowMapWidth), static_cast<float>(ShadowMapHeight)),
    m_shadowScissorRect(0, 0, static_cast<LONG>(ShadowMapWidth), static_cast<LONG>(ShadowMapHeight)),
    m_rtvDescriptorSize(0),
    m_dsvDescriptorSize(0),
    m_cbvSrvDescriptorSize(0),
    m_mappedSceneConstants(nullptr),
    m_indexCount(0),
    m_shadowResourceInSrvState(false),
    m_frameIndex(0),
    m_cameraPosition(kDefaultCameraPosition),
    m_cameraTarget(kDefaultCameraTarget),
    m_lightDirectionBase(kDefaultLightDirection),
    m_ambientColor(kDefaultAmbientColor),
    m_materialBaseColor(kDefaultMaterialBaseColor),
    m_shadowBias(kDefaultShadowBias),
    m_shadowStrength(kDefaultShadowStrength),
    m_pcfRadius(kDefaultPcfRadius),
    m_shadowEnabled(true),
    m_previewEnabled(true),
    m_debugViewMode(DebugViewMode::Lit),
    m_depthVisualizationMin(kDefaultDepthMin),
    m_depthVisualizationMax(kDefaultDepthMax),
    m_sceneConfigLoaded(false),
    m_navigationActive(false),
    m_cameraYawDeg(0.0f),
    m_cameraPitchDeg(0.0f),
    m_navigationMoveSpeed(kDefaultMoveSpeed),
    m_navigationShiftMultiplier(kDefaultShiftMultiplier),
    m_navigationMouseSensitivity(kDefaultMouseSensitivity),
    m_lastUpdateTickMs(0),
    m_sceneSource(SceneSource::StarterBox),
    m_externalSceneLoaded(false)
{
}

void D3D12HelloWindow::OnInit()
{
    LoadSceneConfig();
    SyncViewAnglesFromTarget();
    m_lastUpdateTickMs = GetTickCount64();
    LoadPipeline();
    LoadAssets();
    UpdateWindowCaption();
}

void D3D12HelloWindow::OnKeyDown(UINT8 key)
{
    switch (key)
    {
    case VK_F1:
        m_debugViewMode = static_cast<DebugViewMode>((static_cast<uint32_t>(m_debugViewMode) + 1U) % 3U);
        break;
    case 'P':
        m_shadowEnabled = !m_shadowEnabled;
        break;
    case 'V':
        m_previewEnabled = !m_previewEnabled;
        break;
    case 'O':
        m_shadowBias = ClampValue(m_shadowBias - kShadowBiasStep, kShadowBiasMin, kShadowBiasMax);
        break;
    case 'L':
        m_shadowBias = ClampValue(m_shadowBias + kShadowBiasStep, kShadowBiasMin, kShadowBiasMax);
        break;
    case 'I':
        m_shadowStrength = ClampValue(m_shadowStrength + kShadowStrengthStep, kShadowStrengthMin, kShadowStrengthMax);
        break;
    case 'K':
        m_shadowStrength = ClampValue(m_shadowStrength - kShadowStrengthStep, kShadowStrengthMin, kShadowStrengthMax);
        break;
    case 'J':
        m_pcfRadius = ClampValue(m_pcfRadius - kPcfRadiusStep, kPcfRadiusMin, kPcfRadiusMax);
        break;
    case 'M':
        m_pcfRadius = ClampValue(m_pcfRadius + kPcfRadiusStep, kPcfRadiusMin, kPcfRadiusMax);
        break;
    case 'R':
        m_depthVisualizationMin = ClampValue(m_depthVisualizationMin - kDepthStep, kDepthMinBound, m_depthVisualizationMax - kDepthRangeMinSpan);
        break;
    case 'T':
        m_depthVisualizationMin = ClampValue(m_depthVisualizationMin + kDepthStep, kDepthMinBound, m_depthVisualizationMax - kDepthRangeMinSpan);
        break;
    case 'F':
        m_depthVisualizationMax = ClampValue(m_depthVisualizationMax - kDepthStep, m_depthVisualizationMin + kDepthRangeMinSpan, kDepthMaxBound);
        break;
    case 'G':
        m_depthVisualizationMax = ClampValue(m_depthVisualizationMax + kDepthStep, m_depthVisualizationMin + kDepthRangeMinSpan, kDepthMaxBound);
        break;
    case 'C':
    {
        LoadSceneConfig();
        SyncViewAnglesFromTarget();
        if (m_fence.Get() != nullptr && m_commandQueue.Get() != nullptr)
        {
            WaitForPreviousFrame();
            BuildGeometry();
        }
        break;
    }
    case VK_OEM_PLUS:
    case VK_ADD:
        m_navigationMoveSpeed = ClampValue(m_navigationMoveSpeed + kSpeedAdjustStep, kMoveSpeedMin, kMoveSpeedMax);
        break;
    case VK_OEM_MINUS:
    case VK_SUBTRACT:
        m_navigationMoveSpeed = ClampValue(m_navigationMoveSpeed - kSpeedAdjustStep, kMoveSpeedMin, kMoveSpeedMax);
        break;
    default:
        break;
    }

    UpdateWindowCaption();
}

void D3D12HelloWindow::OnKeyUp(UINT8 /*key*/)
{
}

void D3D12HelloWindow::LoadSceneConfig()
{
    m_sceneSource = SceneSource::StarterBox;
    const std::wstring configPath = GetAssetFullPath(L"shadow_scene.txt");
    std::wifstream input(configPath);
    if (!input.is_open())
    {
        m_sceneConfigLoaded = false;
        return;
    }

    bool anyKeyLoaded = false;
    std::wstring line;
    while (std::getline(input, line))
    {
        const std::wstring trimmed = Trim(line);
        if (trimmed.empty() || trimmed[0] == L'#')
        {
            continue;
        }

        const size_t eq = trimmed.find(L'=');
        if (eq == std::wstring::npos)
        {
            continue;
        }

        const std::wstring key = Trim(trimmed.substr(0, eq));
        const std::wstring value = Trim(trimmed.substr(eq + 1));

        if (key == L"camera_pos")
        {
            anyKeyLoaded = ParseFloat3(value, &m_cameraPosition) || anyKeyLoaded;
        }
        else if (key == L"camera_target")
        {
            anyKeyLoaded = ParseFloat3(value, &m_cameraTarget) || anyKeyLoaded;
        }
        else if (key == L"light_dir")
        {
            anyKeyLoaded = ParseFloat3(value, &m_lightDirectionBase) || anyKeyLoaded;
        }
        else if (key == L"ambient_color")
        {
            anyKeyLoaded = ParseFloat3(value, &m_ambientColor) || anyKeyLoaded;
        }
        else if (key == L"material_base_color")
        {
            anyKeyLoaded = ParseFloat3(value, &m_materialBaseColor) || anyKeyLoaded;
        }
        else if (key == L"shadow_bias")
        {
            anyKeyLoaded = ParseFloat(value, &m_shadowBias) || anyKeyLoaded;
        }
        else if (key == L"shadow_strength")
        {
            anyKeyLoaded = ParseFloat(value, &m_shadowStrength) || anyKeyLoaded;
        }
        else if (key == L"pcf_radius")
        {
            int parsedRadius = m_pcfRadius;
            if (ParseInt(value, &parsedRadius))
            {
                m_pcfRadius = parsedRadius;
                anyKeyLoaded = true;
            }
        }
        else if (key == L"shadow_enabled")
        {
            bool parsed = m_shadowEnabled;
            if (ParseBool(value, &parsed))
            {
                m_shadowEnabled = parsed;
                anyKeyLoaded = true;
            }
        }
        else if (key == L"preview_enabled")
        {
            bool parsed = m_previewEnabled;
            if (ParseBool(value, &parsed))
            {
                m_previewEnabled = parsed;
                anyKeyLoaded = true;
            }
        }
        else if (key == L"depth_min")
        {
            anyKeyLoaded = ParseFloat(value, &m_depthVisualizationMin) || anyKeyLoaded;
        }
        else if (key == L"depth_max")
        {
            anyKeyLoaded = ParseFloat(value, &m_depthVisualizationMax) || anyKeyLoaded;
        }
        else if (key == L"nav_move_speed")
        {
            anyKeyLoaded = ParseFloat(value, &m_navigationMoveSpeed) || anyKeyLoaded;
        }
        else if (key == L"nav_shift_multiplier")
        {
            anyKeyLoaded = ParseFloat(value, &m_navigationShiftMultiplier) || anyKeyLoaded;
        }
        else if (key == L"nav_mouse_sensitivity")
        {
            anyKeyLoaded = ParseFloat(value, &m_navigationMouseSensitivity) || anyKeyLoaded;
        }
        else if (key == L"scene_source")
        {
            if (_wcsicmp(value.c_str(), L"occcity") == 0 ||
                _wcsicmp(value.c_str(), L"bundles_occcity") == 0 ||
                _wcsicmp(value.c_str(), L"bundles") == 0)
            {
                m_sceneSource = SceneSource::BundlesOccCity;
                anyKeyLoaded = true;
            }
            else if (_wcsicmp(value.c_str(), L"starter") == 0 ||
                     _wcsicmp(value.c_str(), L"starter_box") == 0 ||
                     _wcsicmp(value.c_str(), L"default") == 0)
            {
                m_sceneSource = SceneSource::StarterBox;
                anyKeyLoaded = true;
            }
        }
    }

    m_shadowBias = ClampValue(m_shadowBias, kShadowBiasMin, kShadowBiasMax);
    m_shadowStrength = ClampValue(m_shadowStrength, kShadowStrengthMin, kShadowStrengthMax);
    m_pcfRadius = ClampValue(m_pcfRadius, kPcfRadiusMin, kPcfRadiusMax);
    m_depthVisualizationMin = ClampValue(m_depthVisualizationMin, kDepthMinBound, kDepthMaxBound - kDepthRangeMinSpan);
    m_depthVisualizationMax = ClampValue(m_depthVisualizationMax, m_depthVisualizationMin + kDepthRangeMinSpan, kDepthMaxBound);
    m_navigationMoveSpeed = ClampValue(m_navigationMoveSpeed, kMoveSpeedMin, kMoveSpeedMax);
    m_navigationShiftMultiplier = ClampValue(m_navigationShiftMultiplier, 1.0f, 20.0f);
    m_navigationMouseSensitivity = ClampValue(m_navigationMouseSensitivity, kMouseSensitivityMin, kMouseSensitivityMax);
    m_sceneConfigLoaded = anyKeyLoaded;
}

void D3D12HelloWindow::UpdateWindowCaption()
{
    const wchar_t* mode = L"Lit";
    switch (m_debugViewMode)
    {
    case DebugViewMode::ShadowFactor:
        mode = L"ShadowFactor";
        break;
    case DebugViewMode::ShadowDepth:
        mode = L"ShadowDepth";
        break;
    default:
        mode = L"Lit";
        break;
    }

    const wchar_t* sceneSourceText = (m_sceneSource == SceneSource::BundlesOccCity) ? L"BundlesOccCity" : L"StarterBox";
    const wchar_t* sceneLoadText = (m_sceneSource == SceneSource::BundlesOccCity)
        ? (m_externalSceneLoaded ? L"Loaded" : L"Fallback")
        : L"BuiltIn";

    std::wostringstream text;
    text << L"Mode=" << mode
         << L" | Scene=" << sceneSourceText
         << L"(" << sceneLoadText << L")"
         << L" | Shadow=" << (m_shadowEnabled ? L"On" : L"Off")
         << L" | Preview=" << (m_previewEnabled ? L"On" : L"Off")
         << L" | Bias=" << std::fixed << std::setprecision(4) << m_shadowBias
         << L" | Strength=" << std::setprecision(2) << m_shadowStrength
         << L" | PCF=" << m_pcfRadius
         << L" | DepthRange=[" << std::setprecision(2) << m_depthVisualizationMin << L", " << m_depthVisualizationMax << L"]"
         << L" | MoveSpeed=" << std::setprecision(2) << m_navigationMoveSpeed
         << L" | SceneConfig=" << (m_sceneConfigLoaded ? L"Loaded" : L"Default")
         << L" | Keys: RMB+WASDQE Move, +/- Speed, F1/P/V/O/L/I/K/J/M/R/T/F/G/C";

    SetCustomWindowText(text.str().c_str());
}

void D3D12HelloWindow::SyncViewAnglesFromTarget()
{
    XMVECTOR position = XMVectorSet(m_cameraPosition.x, m_cameraPosition.y, m_cameraPosition.z, 1.0f);
    XMVECTOR target = XMVectorSet(m_cameraTarget.x, m_cameraTarget.y, m_cameraTarget.z, 1.0f);
    XMVECTOR dir = XMVector3Normalize(XMVectorSubtract(target, position));

    XMFLOAT3 direction;
    XMStoreFloat3(&direction, dir);

    if (std::abs(direction.x) < 1e-5f && std::abs(direction.y) < 1e-5f && std::abs(direction.z) < 1e-5f)
    {
        direction = XMFLOAT3(0.0f, 0.0f, 1.0f);
    }

    const float pitchRad = std::asin(ClampValue(direction.y, -1.0f, 1.0f));
    const float yawRad = std::atan2(direction.x, direction.z);
    m_cameraPitchDeg = XMConvertToDegrees(pitchRad);
    m_cameraYawDeg = XMConvertToDegrees(yawRad);
}

void D3D12HelloWindow::UpdateNavigation(double deltaSeconds)
{
    HWND hwnd = Win32Application::GetHwnd();
    if (hwnd == nullptr || GetActiveWindow() != hwnd)
    {
        m_navigationActive = false;
        return;
    }

    const bool rmbDown = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
    if (!rmbDown)
    {
        m_navigationActive = false;
        return;
    }

    RECT clientRect = {};
    GetClientRect(hwnd, &clientRect);
    POINT centerPoint = {};
    centerPoint.x = (clientRect.left + clientRect.right) / 2;
    centerPoint.y = (clientRect.top + clientRect.bottom) / 2;
    ClientToScreen(hwnd, &centerPoint);

    POINT cursorPos = {};
    GetCursorPos(&cursorPos);
    const float deltaX = static_cast<float>(cursorPos.x - centerPoint.x);
    const float deltaY = static_cast<float>(cursorPos.y - centerPoint.y);

    if (!m_navigationActive)
    {
        m_navigationActive = true;
    }

    m_cameraYawDeg += deltaX * m_navigationMouseSensitivity;
    m_cameraPitchDeg = ClampValue(m_cameraPitchDeg - deltaY * m_navigationMouseSensitivity, -kPitchLimitDeg, kPitchLimitDeg);
    SetCursorPos(centerPoint.x, centerPoint.y);

    const float yawRad = XMConvertToRadians(m_cameraYawDeg);
    const float pitchRad = XMConvertToRadians(m_cameraPitchDeg);
    XMVECTOR forward = XMVectorSet(
        std::sin(yawRad) * std::cos(pitchRad),
        std::sin(pitchRad),
        std::cos(yawRad) * std::cos(pitchRad),
        0.0f);
    forward = XMVector3Normalize(forward);

    const XMVECTOR worldUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    XMVECTOR right = XMVector3Normalize(XMVector3Cross(worldUp, forward));
    XMVECTOR moveDir = XMVectorZero();

    if (GetAsyncKeyState('W') & 0x8000) { moveDir = XMVectorAdd(moveDir, forward); }
    if (GetAsyncKeyState('S') & 0x8000) { moveDir = XMVectorSubtract(moveDir, forward); }
    if (GetAsyncKeyState('D') & 0x8000) { moveDir = XMVectorAdd(moveDir, right); }
    if (GetAsyncKeyState('A') & 0x8000) { moveDir = XMVectorSubtract(moveDir, right); }
    if (GetAsyncKeyState('E') & 0x8000) { moveDir = XMVectorAdd(moveDir, worldUp); }
    if (GetAsyncKeyState('Q') & 0x8000) { moveDir = XMVectorSubtract(moveDir, worldUp); }

    XMFLOAT3 moveDirValue;
    XMStoreFloat3(&moveDirValue, moveDir);
    const bool hasMoveInput =
        std::abs(moveDirValue.x) > 1e-5f ||
        std::abs(moveDirValue.y) > 1e-5f ||
        std::abs(moveDirValue.z) > 1e-5f;

    if (hasMoveInput)
    {
        moveDir = XMVector3Normalize(moveDir);
        float speed = m_navigationMoveSpeed;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000)
        {
            speed *= m_navigationShiftMultiplier;
        }

        XMVECTOR position = XMVectorSet(m_cameraPosition.x, m_cameraPosition.y, m_cameraPosition.z, 1.0f);
        position = XMVectorAdd(position, XMVectorScale(moveDir, static_cast<float>(speed * deltaSeconds)));
        XMStoreFloat3(&m_cameraPosition, position);
    }

    XMVECTOR position = XMVectorSet(m_cameraPosition.x, m_cameraPosition.y, m_cameraPosition.z, 1.0f);
    XMVECTOR target = XMVectorAdd(position, forward);
    XMStoreFloat3(&m_cameraTarget, target);
}

void D3D12HelloWindow::LoadPipeline()
{
    UINT dxgiFactoryFlags = 0;

#if defined(_DEBUG)
    {
        ComPtr<ID3D12Debug> debugController;
        if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
        {
            debugController->EnableDebugLayer();
            dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
        }
    }
#endif

    ComPtr<IDXGIFactory4> factory;
    ThrowIfFailed(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&factory)));

    if (m_useWarpDevice)
    {
        ComPtr<IDXGIAdapter> warpAdapter;
        ThrowIfFailed(factory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter)));
        ThrowIfFailed(D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)));
    }
    else
    {
        ComPtr<IDXGIAdapter1> hardwareAdapter;
        GetHardwareAdapter(factory.Get(), &hardwareAdapter);
        ThrowIfFailed(D3D12CreateDevice(hardwareAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&m_device)));
    }

    D3D12_COMMAND_QUEUE_DESC queueDesc = {};
    queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
    ThrowIfFailed(m_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&m_commandQueue)));

    DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
    swapChainDesc.BufferCount = FrameCount;
    swapChainDesc.Width = m_width;
    swapChainDesc.Height = m_height;
    swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    swapChainDesc.SampleDesc.Count = 1;

    ComPtr<IDXGISwapChain1> swapChain;
    ThrowIfFailed(factory->CreateSwapChainForHwnd(
        m_commandQueue.Get(),
        Win32Application::GetHwnd(),
        &swapChainDesc,
        nullptr,
        nullptr,
        &swapChain));

    ThrowIfFailed(factory->MakeWindowAssociation(Win32Application::GetHwnd(), DXGI_MWA_NO_ALT_ENTER));
    ThrowIfFailed(swapChain.As(&m_swapChain));
    m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();

    D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
    rtvHeapDesc.NumDescriptors = FrameCount;
    rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ThrowIfFailed(m_device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&m_rtvHeap)));
    m_rtvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
    dsvHeapDesc.NumDescriptors = 2; // scene depth + shadow depth
    dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
    dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ThrowIfFailed(m_device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap)));
    m_dsvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);

    D3D12_DESCRIPTOR_HEAP_DESC cbvSrvHeapDesc = {};
    cbvSrvHeapDesc.NumDescriptors = 2; // scene cbv + shadow srv
    cbvSrvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    cbvSrvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    ThrowIfFailed(m_device->CreateDescriptorHeap(&cbvSrvHeapDesc, IID_PPV_ARGS(&m_cbvSrvHeap)));
    m_cbvSrvDescriptorSize = m_device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    {
        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(m_rtvHeap->GetCPUDescriptorHandleForHeapStart());
        for (UINT n = 0; n < FrameCount; ++n)
        {
            ThrowIfFailed(m_swapChain->GetBuffer(n, IID_PPV_ARGS(&m_renderTargets[n])));
            m_device->CreateRenderTargetView(m_renderTargets[n].Get(), nullptr, rtvHandle);
            rtvHandle.Offset(1, m_rtvDescriptorSize);
        }
    }

    ThrowIfFailed(m_device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&m_commandAllocator)));
}

void D3D12HelloWindow::LoadAssets()
{
    {
        CD3DX12_DESCRIPTOR_RANGE ranges[2];
        ranges[0].Init(D3D12_DESCRIPTOR_RANGE_TYPE_CBV, 1, 0);
        ranges[1].Init(D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0);

        CD3DX12_ROOT_PARAMETER rootParameters[2];
        rootParameters[0].InitAsDescriptorTable(1, &ranges[0], D3D12_SHADER_VISIBILITY_ALL);
        rootParameters[1].InitAsDescriptorTable(1, &ranges[1], D3D12_SHADER_VISIBILITY_PIXEL);

        CD3DX12_STATIC_SAMPLER_DESC samplerDesc(
            0,
            D3D12_FILTER_MIN_MAG_MIP_LINEAR,
            D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
            D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
            D3D12_TEXTURE_ADDRESS_MODE_CLAMP);

        CD3DX12_ROOT_SIGNATURE_DESC rootSignatureDesc;
        rootSignatureDesc.Init(
            _countof(rootParameters),
            rootParameters,
            1,
            &samplerDesc,
            D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

        ComPtr<ID3DBlob> signature;
        ComPtr<ID3DBlob> error;
        ThrowIfFailed(D3D12SerializeRootSignature(
            &rootSignatureDesc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &signature,
            &error));
        ThrowIfFailed(m_device->CreateRootSignature(
            0,
            signature->GetBufferPointer(),
            signature->GetBufferSize(),
            IID_PPV_ARGS(&m_rootSignature)));
    }

    UINT8* vsSceneData = nullptr;
    UINT8* psSceneData = nullptr;
    UINT8* vsShadowData = nullptr;
    UINT vsSceneDataLength = 0;
    UINT psSceneDataLength = 0;
    UINT vsShadowDataLength = 0;

    ThrowIfFailed(ReadDataFromFile(GetAssetFullPath(L"shaders_VSSceneMain.cso").c_str(), &vsSceneData, &vsSceneDataLength));
    ThrowIfFailed(ReadDataFromFile(GetAssetFullPath(L"shaders_PSSceneMain.cso").c_str(), &psSceneData, &psSceneDataLength));
    ThrowIfFailed(ReadDataFromFile(GetAssetFullPath(L"shaders_VSShadowMain.cso").c_str(), &vsShadowData, &vsShadowDataLength));

    D3D12_INPUT_ELEMENT_DESC inputElementDescs[] =
    {
        { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };

    {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
        psoDesc.InputLayout = { inputElementDescs, _countof(inputElementDescs) };
        psoDesc.pRootSignature = m_rootSignature.Get();
        psoDesc.VS = CD3DX12_SHADER_BYTECODE(vsSceneData, vsSceneDataLength);
        psoDesc.PS = CD3DX12_SHADER_BYTECODE(psSceneData, psSceneDataLength);
        psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
        psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
        psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
        psoDesc.SampleMask = UINT_MAX;
        psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        psoDesc.NumRenderTargets = 1;
        psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
        psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        psoDesc.SampleDesc.Count = 1;
        ThrowIfFailed(m_device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&m_scenePipelineState)));
    }

    {
        D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = {};
        psoDesc.InputLayout = { inputElementDescs, _countof(inputElementDescs) };
        psoDesc.pRootSignature = m_rootSignature.Get();
        psoDesc.VS = CD3DX12_SHADER_BYTECODE(vsShadowData, vsShadowDataLength);
        psoDesc.PS = {};
        psoDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
        psoDesc.RasterizerState.DepthBias = 1000;
        psoDesc.RasterizerState.DepthBiasClamp = 0.0f;
        psoDesc.RasterizerState.SlopeScaledDepthBias = 1.5f;
        psoDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
        psoDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
        psoDesc.SampleMask = UINT_MAX;
        psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        psoDesc.NumRenderTargets = 0;
        psoDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        psoDesc.SampleDesc.Count = 1;
        ThrowIfFailed(m_device->CreateGraphicsPipelineState(&psoDesc, IID_PPV_ARGS(&m_shadowPipelineState)));
    }

    delete[] vsSceneData;
    delete[] psSceneData;
    delete[] vsShadowData;

    ThrowIfFailed(m_device->CreateCommandList(
        0,
        D3D12_COMMAND_LIST_TYPE_DIRECT,
        m_commandAllocator.Get(),
        m_scenePipelineState.Get(),
        IID_PPV_ARGS(&m_commandList)));
    ThrowIfFailed(m_commandList->Close());

    // Depth resources: scene depth.
    {
        D3D12_CLEAR_VALUE clearValue = {};
        clearValue.Format = DXGI_FORMAT_D32_FLOAT;
        clearValue.DepthStencil.Depth = 1.0f;

        CD3DX12_RESOURCE_DESC depthDesc = CD3DX12_RESOURCE_DESC::Tex2D(
            DXGI_FORMAT_D32_FLOAT,
            m_width,
            m_height,
            1,
            1,
            1,
            0,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

        ThrowIfFailed(m_device->CreateCommittedResource(
            &CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT),
            D3D12_HEAP_FLAG_NONE,
            &depthDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &clearValue,
            IID_PPV_ARGS(&m_sceneDepth)));

        m_sceneDepthDsv = m_dsvHeap->GetCPUDescriptorHandleForHeapStart();
        m_device->CreateDepthStencilView(m_sceneDepth.Get(), nullptr, m_sceneDepthDsv);
    }

    // Shadow depth resource: typeless resource with DSV + SRV views.
    {
        D3D12_CLEAR_VALUE clearValue = {};
        clearValue.Format = DXGI_FORMAT_D32_FLOAT;
        clearValue.DepthStencil.Depth = 1.0f;

        CD3DX12_RESOURCE_DESC shadowDesc = CD3DX12_RESOURCE_DESC::Tex2D(
            DXGI_FORMAT_R32_TYPELESS,
            ShadowMapWidth,
            ShadowMapHeight,
            1,
            1,
            1,
            0,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);

        ThrowIfFailed(m_device->CreateCommittedResource(
            &CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT),
            D3D12_HEAP_FLAG_NONE,
            &shadowDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &clearValue,
            IID_PPV_ARGS(&m_shadowDepth)));

        CD3DX12_CPU_DESCRIPTOR_HANDLE shadowDsvHandle(
            m_dsvHeap->GetCPUDescriptorHandleForHeapStart(),
            1,
            m_dsvDescriptorSize);

        D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
        dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
        dsvDesc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        dsvDesc.Flags = D3D12_DSV_FLAG_NONE;
        m_shadowDepthDsv = shadowDsvHandle;
        m_device->CreateDepthStencilView(m_shadowDepth.Get(), &dsvDesc, m_shadowDepthDsv);

        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = 1;

        CD3DX12_CPU_DESCRIPTOR_HANDLE srvHandle(
            m_cbvSrvHeap->GetCPUDescriptorHandleForHeapStart(),
            1,
            m_cbvSrvDescriptorSize);
        m_device->CreateShaderResourceView(m_shadowDepth.Get(), &srvDesc, srvHandle);
    }

    // Constant buffer.
    {
        const UINT cbSize = CalculateConstantBufferByteSize(sizeof(SceneConstants));
        ThrowIfFailed(m_device->CreateCommittedResource(
            &CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD),
            D3D12_HEAP_FLAG_NONE,
            &CD3DX12_RESOURCE_DESC::Buffer(cbSize),
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&m_constantBuffer)));

        D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc = {};
        cbvDesc.BufferLocation = m_constantBuffer->GetGPUVirtualAddress();
        cbvDesc.SizeInBytes = cbSize;
        m_device->CreateConstantBufferView(&cbvDesc, m_cbvSrvHeap->GetCPUDescriptorHandleForHeapStart());

        CD3DX12_RANGE readRange(0, 0);
        ThrowIfFailed(m_constantBuffer->Map(0, &readRange, reinterpret_cast<void**>(&m_mappedSceneConstants)));
    }

    m_cbvHandle = m_cbvSrvHeap->GetGPUDescriptorHandleForHeapStart();
    m_shadowSrvHandle = m_cbvHandle;
    m_shadowSrvHandle.ptr += static_cast<SIZE_T>(m_cbvSrvDescriptorSize);

    BuildGeometry();
    UpdateConstants();

    ThrowIfFailed(m_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)));
    m_fenceValue = 1;

    m_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
    if (m_fenceEvent == nullptr)
    {
        ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()));
    }
}

void D3D12HelloWindow::BuildGeometry()
{
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    m_externalSceneLoaded = false;

    const auto buildStarterGeometry = [&vertices, &indices]()
    {
        vertices =
        {
            // Cube front
            {{-0.5f, 0.0f,  0.5f}, {0.0f, 0.0f, 1.0f}},
            {{ 0.5f, 0.0f,  0.5f}, {0.0f, 0.0f, 1.0f}},
            {{ 0.5f, 1.0f,  0.5f}, {0.0f, 0.0f, 1.0f}},
            {{-0.5f, 1.0f,  0.5f}, {0.0f, 0.0f, 1.0f}},
            // Cube back
            {{ 0.5f, 0.0f, -0.5f}, {0.0f, 0.0f, -1.0f}},
            {{-0.5f, 0.0f, -0.5f}, {0.0f, 0.0f, -1.0f}},
            {{-0.5f, 1.0f, -0.5f}, {0.0f, 0.0f, -1.0f}},
            {{ 0.5f, 1.0f, -0.5f}, {0.0f, 0.0f, -1.0f}},
            // Cube left
            {{-0.5f, 0.0f, -0.5f}, {-1.0f, 0.0f, 0.0f}},
            {{-0.5f, 0.0f,  0.5f}, {-1.0f, 0.0f, 0.0f}},
            {{-0.5f, 1.0f,  0.5f}, {-1.0f, 0.0f, 0.0f}},
            {{-0.5f, 1.0f, -0.5f}, {-1.0f, 0.0f, 0.0f}},
            // Cube right
            {{ 0.5f, 0.0f,  0.5f}, {1.0f, 0.0f, 0.0f}},
            {{ 0.5f, 0.0f, -0.5f}, {1.0f, 0.0f, 0.0f}},
            {{ 0.5f, 1.0f, -0.5f}, {1.0f, 0.0f, 0.0f}},
            {{ 0.5f, 1.0f,  0.5f}, {1.0f, 0.0f, 0.0f}},
            // Cube top
            {{-0.5f, 1.0f,  0.5f}, {0.0f, 1.0f, 0.0f}},
            {{ 0.5f, 1.0f,  0.5f}, {0.0f, 1.0f, 0.0f}},
            {{ 0.5f, 1.0f, -0.5f}, {0.0f, 1.0f, 0.0f}},
            {{-0.5f, 1.0f, -0.5f}, {0.0f, 1.0f, 0.0f}},
            // Cube bottom
            {{-0.5f, 0.0f, -0.5f}, {0.0f, -1.0f, 0.0f}},
            {{ 0.5f, 0.0f, -0.5f}, {0.0f, -1.0f, 0.0f}},
            {{ 0.5f, 0.0f,  0.5f}, {0.0f, -1.0f, 0.0f}},
            {{-0.5f, 0.0f,  0.5f}, {0.0f, -1.0f, 0.0f}},
            // Ground plane
            {{-3.0f, -0.001f, -3.0f}, {0.0f, 1.0f, 0.0f}},
            {{ 3.0f, -0.001f, -3.0f}, {0.0f, 1.0f, 0.0f}},
            {{ 3.0f, -0.001f,  3.0f}, {0.0f, 1.0f, 0.0f}},
            {{-3.0f, -0.001f,  3.0f}, {0.0f, 1.0f, 0.0f}},
        };

        indices =
        {
             0,  1,  2,   0,  2,  3,
             4,  5,  6,   4,  6,  7,
             8,  9, 10,   8, 10, 11,
            12, 13, 14,  12, 14, 15,
            16, 17, 18,  16, 18, 19,
            20, 21, 22,  20, 22, 23,
            24, 25, 26,  24, 26, 27,
        };
    };

    const auto tryLoadOccCityGeometry = [&]() -> bool
    {
        std::wstring occcityPath;
        if (!ResolveOccCityPath(&occcityPath))
        {
            return false;
        }

        byte* rawData = nullptr;
        UINT rawSize = 0;
        if (FAILED(ReadDataFromFile(occcityPath.c_str(), &rawData, &rawSize)) || rawData == nullptr)
        {
            return false;
        }

        std::unique_ptr<byte, decltype(&free)> rawGuard(rawData, &free);
        if (rawSize < kOccCityIndexDataOffset + kOccCityIndexDataSize)
        {
            return false;
        }

        if ((kOccCityVertexDataSize % kOccCityVertexStride) != 0U ||
            (kOccCityIndexDataSize % static_cast<UINT>(sizeof(uint32_t))) != 0U)
        {
            return false;
        }

        const UINT vertexCount = kOccCityVertexDataSize / kOccCityVertexStride;
        const UINT indexCount = kOccCityIndexDataSize / static_cast<UINT>(sizeof(uint32_t));
        if (vertexCount == 0 || indexCount == 0)
        {
            return false;
        }

        vertices.resize(vertexCount);
        const byte* vertexBytes = rawData + kOccCityVertexDataOffset;
        for (UINT i = 0; i < vertexCount; ++i)
        {
            const byte* src = vertexBytes + static_cast<size_t>(i) * kOccCityVertexStride;
            const float* position = reinterpret_cast<const float*>(src + 0);
            const float* normal = reinterpret_cast<const float*>(src + 12);
            vertices[i].position = XMFLOAT3(position[0], position[1], position[2]);
            vertices[i].normal = XMFLOAT3(normal[0], normal[1], normal[2]);
        }

        indices.resize(indexCount);
        std::memcpy(indices.data(), rawData + kOccCityIndexDataOffset, static_cast<size_t>(kOccCityIndexDataSize));

        // Normalize imported city scene into starter sample's expected world scale.
        XMFLOAT3 minPosition(
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max(),
            std::numeric_limits<float>::max());
        XMFLOAT3 maxPosition(
            -std::numeric_limits<float>::max(),
            -std::numeric_limits<float>::max(),
            -std::numeric_limits<float>::max());

        for (const Vertex& vertex : vertices)
        {
            minPosition.x = (std::min)(minPosition.x, vertex.position.x);
            minPosition.y = (std::min)(minPosition.y, vertex.position.y);
            minPosition.z = (std::min)(minPosition.z, vertex.position.z);
            maxPosition.x = (std::max)(maxPosition.x, vertex.position.x);
            maxPosition.y = (std::max)(maxPosition.y, vertex.position.y);
            maxPosition.z = (std::max)(maxPosition.z, vertex.position.z);
        }

        const XMFLOAT3 center(
            (minPosition.x + maxPosition.x) * 0.5f,
            (minPosition.y + maxPosition.y) * 0.5f,
            (minPosition.z + maxPosition.z) * 0.5f);
        const float extentX = maxPosition.x - minPosition.x;
        const float extentY = maxPosition.y - minPosition.y;
        const float extentZ = maxPosition.z - minPosition.z;
        const float maxExtent = (std::max)(extentX, (std::max)(extentY, extentZ));
        if (maxExtent < 1e-5f)
        {
            return false;
        }

        const float targetExtent = 10.0f;
        const float scale = targetExtent / maxExtent;
        float normalizedMinY = std::numeric_limits<float>::max();
        for (Vertex& vertex : vertices)
        {
            vertex.position.x = (vertex.position.x - center.x) * scale;
            vertex.position.y = (vertex.position.y - center.y) * scale;
            vertex.position.z = (vertex.position.z - center.z) * scale;
            normalizedMinY = (std::min)(normalizedMinY, vertex.position.y);
        }

        for (Vertex& vertex : vertices)
        {
            vertex.position.y -= normalizedMinY;
        }

        m_cameraPosition = XMFLOAT3(8.0f, 5.5f, -10.0f);
        m_cameraTarget = XMFLOAT3(0.0f, 2.0f, 0.0f);
        SyncViewAnglesFromTarget();
        m_externalSceneLoaded = true;
        return true;
    };

    if (m_sceneSource == SceneSource::BundlesOccCity)
    {
        if (!tryLoadOccCityGeometry())
        {
            OutputDebugStringW(L"[ShadowmapStarter] occcity scene load failed, fallback to starter box.\n");
            buildStarterGeometry();
        }
    }
    else
    {
        buildStarterGeometry();
    }

    if (vertices.empty() || indices.empty())
    {
        buildStarterGeometry();
        m_externalSceneLoaded = false;
    }

    const UINT vertexBufferSize = static_cast<UINT>(vertices.size() * sizeof(Vertex));
    const UINT indexBufferSize = static_cast<UINT>(indices.size() * sizeof(uint32_t));
    m_indexCount = static_cast<UINT>(indices.size());

    ThrowIfFailed(m_device->CreateCommittedResource(
        &CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD),
        D3D12_HEAP_FLAG_NONE,
        &CD3DX12_RESOURCE_DESC::Buffer(vertexBufferSize),
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&m_vertexBuffer)));

    ThrowIfFailed(m_device->CreateCommittedResource(
        &CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD),
        D3D12_HEAP_FLAG_NONE,
        &CD3DX12_RESOURCE_DESC::Buffer(indexBufferSize),
        D3D12_RESOURCE_STATE_GENERIC_READ,
        nullptr,
        IID_PPV_ARGS(&m_indexBuffer)));

    {
        UINT8* vertexDataBegin = nullptr;
        CD3DX12_RANGE readRange(0, 0);
        ThrowIfFailed(m_vertexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&vertexDataBegin)));
        memcpy(vertexDataBegin, vertices.data(), vertexBufferSize);
        m_vertexBuffer->Unmap(0, nullptr);
    }

    {
        UINT8* indexDataBegin = nullptr;
        CD3DX12_RANGE readRange(0, 0);
        ThrowIfFailed(m_indexBuffer->Map(0, &readRange, reinterpret_cast<void**>(&indexDataBegin)));
        memcpy(indexDataBegin, indices.data(), indexBufferSize);
        m_indexBuffer->Unmap(0, nullptr);
    }

    m_vertexBufferView.BufferLocation = m_vertexBuffer->GetGPUVirtualAddress();
    m_vertexBufferView.StrideInBytes = sizeof(Vertex);
    m_vertexBufferView.SizeInBytes = vertexBufferSize;

    m_indexBufferView.BufferLocation = m_indexBuffer->GetGPUVirtualAddress();
    m_indexBufferView.Format = DXGI_FORMAT_R32_UINT;
    m_indexBufferView.SizeInBytes = indexBufferSize;
}

void D3D12HelloWindow::UpdateConstants()
{
    const XMVECTOR cameraPos = XMVectorSet(m_cameraPosition.x, m_cameraPosition.y, m_cameraPosition.z, 1.0f);
    const XMVECTOR sceneTarget = XMVectorSet(m_cameraTarget.x, m_cameraTarget.y, m_cameraTarget.z, 1.0f);
    const XMVECTOR up = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    const XMMATRIX view = XMMatrixLookAtLH(cameraPos, sceneTarget, up);
    const XMMATRIX proj = XMMatrixPerspectiveFovLH(XM_PIDIV4, m_aspectRatio, 0.1f, 100.0f);
    const XMMATRIX viewProj = XMMatrixMultiply(view, proj);

    const float t = static_cast<float>(GetTickCount64() & 0xFFFF) * 0.001f;
    const XMVECTOR baseLightDir = XMVectorSet(m_lightDirectionBase.x, m_lightDirectionBase.y, m_lightDirectionBase.z, 0.0f);
    const XMVECTOR orbitOffset = XMVectorSet(kLightOrbitAmplitude * std::cos(t), 0.0f, kLightOrbitAmplitude * std::sin(t), 0.0f);
    const XMVECTOR lightDir = XMVector3Normalize(XMVectorAdd(baseLightDir, orbitOffset));
    const float lightDistance = m_externalSceneLoaded ? 14.0f : 6.0f;
    const float lightOrthoSize = m_externalSceneLoaded ? 16.0f : 10.0f;
    const float lightFarPlane = m_externalSceneLoaded ? 40.0f : 20.0f;
    const XMVECTOR lightPos = XMVectorScale(lightDir, -lightDistance);
    const XMMATRIX lightView = XMMatrixLookAtLH(lightPos, sceneTarget, up);
    const XMMATRIX lightProj = XMMatrixOrthographicLH(lightOrthoSize, lightOrthoSize, 0.5f, lightFarPlane);
    const XMMATRIX lightViewProj = XMMatrixMultiply(lightView, lightProj);

    // HLSL constant-buffer matrices are column-major by default, so transpose CPU matrices before upload.
    XMStoreFloat4x4(&m_mappedSceneConstants->viewProj, XMMatrixTranspose(viewProj));
    XMStoreFloat4x4(&m_mappedSceneConstants->lightViewProj, XMMatrixTranspose(lightViewProj));
    XMStoreFloat4(
        &m_mappedSceneConstants->lightDirAndBias,
        XMVectorSet(XMVectorGetX(lightDir), XMVectorGetY(lightDir), XMVectorGetZ(lightDir), m_shadowBias));
    m_mappedSceneConstants->ambientAndStrength = XMFLOAT4(m_ambientColor.x, m_ambientColor.y, m_ambientColor.z, 1.0f);
    m_mappedSceneConstants->shadowTexelSizeAndPadding = XMFLOAT4(1.0f / ShadowMapWidth, 1.0f / ShadowMapHeight, 0.0f, 0.0f);
    m_mappedSceneConstants->materialBaseColor = XMFLOAT4(m_materialBaseColor.x, m_materialBaseColor.y, m_materialBaseColor.z, 1.0f);
    m_mappedSceneConstants->shadowControl = XMFLOAT4(
        m_shadowEnabled ? 1.0f : 0.0f,
        m_shadowStrength,
        static_cast<float>(m_pcfRadius),
        static_cast<float>(m_debugViewMode));
    m_mappedSceneConstants->depthPreviewControl = XMFLOAT4(
        m_depthVisualizationMin,
        m_depthVisualizationMax,
        m_previewEnabled ? 1.0f : 0.0f,
        kShadowPreviewSize);
    m_mappedSceneConstants->screenAndPadding = XMFLOAT4(static_cast<float>(m_width), static_cast<float>(m_height), 0.0f, 0.0f);
}

void D3D12HelloWindow::OnUpdate()
{
    const uint64_t nowMs = GetTickCount64();
    double deltaSeconds = 0.0;
    if (m_lastUpdateTickMs != 0)
    {
        deltaSeconds = static_cast<double>(nowMs - m_lastUpdateTickMs) / 1000.0;
    }
    m_lastUpdateTickMs = nowMs;

    UpdateNavigation(deltaSeconds);
    UpdateConstants();
    UpdateWindowCaption();
}

void D3D12HelloWindow::OnRender()
{
    PopulateCommandList();

    ID3D12CommandList* ppCommandLists[] = { m_commandList.Get() };
    m_commandQueue->ExecuteCommandLists(_countof(ppCommandLists), ppCommandLists);
    ThrowIfFailed(m_swapChain->Present(1, 0));

    WaitForPreviousFrame();
    InvalidateRect(Win32Application::GetHwnd(), nullptr, FALSE);
}

void D3D12HelloWindow::OnDestroy()
{
    WaitForPreviousFrame();
    if (m_constantBuffer)
    {
        m_constantBuffer->Unmap(0, nullptr);
        m_mappedSceneConstants = nullptr;
    }
    CloseHandle(m_fenceEvent);
}

void D3D12HelloWindow::PopulateCommandList()
{
    ThrowIfFailed(m_commandAllocator->Reset());
    ThrowIfFailed(m_commandList->Reset(m_commandAllocator.Get(), m_scenePipelineState.Get()));

    ID3D12DescriptorHeap* descriptorHeaps[] = { m_cbvSrvHeap.Get() };
    m_commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);
    m_commandList->SetGraphicsRootSignature(m_rootSignature.Get());
    m_commandList->SetGraphicsRootDescriptorTable(0, m_cbvHandle);

    // 1) Shadow pass
    if (m_shadowResourceInSrvState)
    {
        m_commandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(
            m_shadowDepth.Get(),
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_DEPTH_WRITE));
        m_shadowResourceInSrvState = false;
    }

    m_commandList->RSSetViewports(1, &m_shadowViewport);
    m_commandList->RSSetScissorRects(1, &m_shadowScissorRect);
    m_commandList->OMSetRenderTargets(0, nullptr, FALSE, &m_shadowDepthDsv);
    m_commandList->ClearDepthStencilView(m_shadowDepthDsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    m_commandList->SetPipelineState(m_shadowPipelineState.Get());
    m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_commandList->IASetVertexBuffers(0, 1, &m_vertexBufferView);
    m_commandList->IASetIndexBuffer(&m_indexBufferView);
    m_commandList->DrawIndexedInstanced(m_indexCount, 1, 0, 0, 0);

    m_commandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(
        m_shadowDepth.Get(),
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE));
    m_shadowResourceInSrvState = true;

    // 2) Scene pass
    m_commandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(
        m_renderTargets[m_frameIndex].Get(),
        D3D12_RESOURCE_STATE_PRESENT,
        D3D12_RESOURCE_STATE_RENDER_TARGET));

    CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
        m_rtvHeap->GetCPUDescriptorHandleForHeapStart(),
        m_frameIndex,
        m_rtvDescriptorSize);

    m_commandList->RSSetViewports(1, &m_viewport);
    m_commandList->RSSetScissorRects(1, &m_scissorRect);
    m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &m_sceneDepthDsv);

    const float clearColor[] = { 0.06f, 0.10f, 0.16f, 1.0f };
    m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
    m_commandList->ClearDepthStencilView(m_sceneDepthDsv, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

    m_commandList->SetPipelineState(m_scenePipelineState.Get());
    m_commandList->SetGraphicsRootDescriptorTable(1, m_shadowSrvHandle);
    m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    m_commandList->IASetVertexBuffers(0, 1, &m_vertexBufferView);
    m_commandList->IASetIndexBuffer(&m_indexBufferView);
    m_commandList->DrawIndexedInstanced(m_indexCount, 1, 0, 0, 0);

    m_commandList->ResourceBarrier(1, &CD3DX12_RESOURCE_BARRIER::Transition(
        m_renderTargets[m_frameIndex].Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT));

    ThrowIfFailed(m_commandList->Close());
}

void D3D12HelloWindow::WaitForPreviousFrame()
{
    const UINT64 fence = m_fenceValue;
    ThrowIfFailed(m_commandQueue->Signal(m_fence.Get(), fence));
    m_fenceValue++;

    if (m_fence->GetCompletedValue() < fence)
    {
        ThrowIfFailed(m_fence->SetEventOnCompletion(fence, m_fenceEvent));
        WaitForSingleObject(m_fenceEvent, INFINITE);
    }

    m_frameIndex = m_swapChain->GetCurrentBackBufferIndex();
}
