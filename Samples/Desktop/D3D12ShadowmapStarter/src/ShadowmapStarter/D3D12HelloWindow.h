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

#pragma once

#include "DXSample.h"
#include <cstdint>

using Microsoft::WRL::ComPtr;
using namespace DirectX;

class D3D12HelloWindow : public DXSample
{
public:
    D3D12HelloWindow(UINT width, UINT height, std::wstring name);

    virtual void OnInit();
    virtual void OnUpdate();
    virtual void OnRender();
    virtual void OnDestroy();
    virtual void OnKeyDown(UINT8 key);
    virtual void OnKeyUp(UINT8 key);

private:
    static const UINT FrameCount = 2;
    static const UINT ShadowMapWidth = 1024;
    static const UINT ShadowMapHeight = 1024;
    enum class SceneSource : uint32_t
    {
        StarterBox = 0,
        BundlesOccCity = 1
    };

    enum class DebugViewMode : uint32_t
    {
        Lit = 0,
        ShadowFactor = 1,
        ShadowDepth = 2
    };

    struct Vertex
    {
        XMFLOAT3 position;
        XMFLOAT3 normal;
    };

    struct alignas(16) SceneConstants
    {
        XMFLOAT4X4 viewProj;
        XMFLOAT4X4 lightViewProj;
        XMFLOAT4 lightDirAndBias;
        XMFLOAT4 ambientAndStrength;
        XMFLOAT4 shadowTexelSizeAndPadding;
        XMFLOAT4 materialBaseColor;
        XMFLOAT4 shadowControl;
        XMFLOAT4 depthPreviewControl;
        XMFLOAT4 screenAndPadding;
    };

    // Pipeline objects.
    CD3DX12_VIEWPORT m_viewport;
    CD3DX12_RECT m_scissorRect;
    CD3DX12_VIEWPORT m_shadowViewport;
    CD3DX12_RECT m_shadowScissorRect;
    ComPtr<IDXGISwapChain3> m_swapChain;
    ComPtr<ID3D12Device> m_device;
    ComPtr<ID3D12Resource> m_renderTargets[FrameCount];
    ComPtr<ID3D12CommandAllocator> m_commandAllocator;
    ComPtr<ID3D12CommandQueue> m_commandQueue;
    ComPtr<ID3D12RootSignature> m_rootSignature;
    ComPtr<ID3D12DescriptorHeap> m_rtvHeap;
    ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
    ComPtr<ID3D12DescriptorHeap> m_cbvSrvHeap;
    ComPtr<ID3D12PipelineState> m_scenePipelineState;
    ComPtr<ID3D12PipelineState> m_shadowPipelineState;
    ComPtr<ID3D12GraphicsCommandList> m_commandList;
    UINT m_rtvDescriptorSize;
    UINT m_dsvDescriptorSize;
    UINT m_cbvSrvDescriptorSize;

    // App resources.
    ComPtr<ID3D12Resource> m_sceneDepth;
    ComPtr<ID3D12Resource> m_shadowDepth;
    ComPtr<ID3D12Resource> m_vertexBuffer;
    ComPtr<ID3D12Resource> m_indexBuffer;
    ComPtr<ID3D12Resource> m_constantBuffer;
    D3D12_VERTEX_BUFFER_VIEW m_vertexBufferView;
    D3D12_INDEX_BUFFER_VIEW m_indexBufferView;
    D3D12_GPU_DESCRIPTOR_HANDLE m_cbvHandle;
    D3D12_GPU_DESCRIPTOR_HANDLE m_shadowSrvHandle;
    D3D12_CPU_DESCRIPTOR_HANDLE m_sceneDepthDsv;
    D3D12_CPU_DESCRIPTOR_HANDLE m_shadowDepthDsv;
    SceneConstants* m_mappedSceneConstants;
    UINT m_indexCount;
    bool m_shadowResourceInSrvState;

    // Synchronization objects.
    UINT m_frameIndex;
    HANDLE m_fenceEvent;
    ComPtr<ID3D12Fence> m_fence;
    UINT64 m_fenceValue;

    XMFLOAT3 m_cameraPosition;
    XMFLOAT3 m_cameraTarget;
    XMFLOAT3 m_lightDirectionBase;
    XMFLOAT3 m_ambientColor;
    XMFLOAT3 m_materialBaseColor;
    float m_shadowBias;
    float m_shadowStrength;
    int m_pcfRadius;
    bool m_shadowEnabled;
    bool m_previewEnabled;
    DebugViewMode m_debugViewMode;
    float m_depthVisualizationMin;
    float m_depthVisualizationMax;
    bool m_sceneConfigLoaded;
    bool m_navigationActive;
    float m_cameraYawDeg;
    float m_cameraPitchDeg;
    float m_navigationMoveSpeed;
    float m_navigationShiftMultiplier;
    float m_navigationMouseSensitivity;
    uint64_t m_lastUpdateTickMs;
    SceneSource m_sceneSource;
    bool m_externalSceneLoaded;

    void LoadPipeline();
    void LoadAssets();
    void PopulateCommandList();
    void WaitForPreviousFrame();
    void BuildGeometry();
    void UpdateConstants();
    void UpdateWindowCaption();
    void LoadSceneConfig();
    void UpdateNavigation(double deltaSeconds);
    void SyncViewAnglesFromTarget();
};
