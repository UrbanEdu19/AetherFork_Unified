// Part of hotcofvie_core.cpp: screenshots of the game picture (present callback, readback, JPEG).

// ---------------------------------------------------------------- screenshots
//
// `shot <name>` (command file only): the next presented frame is copied (present callback, ABI 1.4: barriers and
// CopyTextureRegion recorded into the overlay's open list) into a readback buffer, a fence is signalled two
// presents later, and once it passes the pixels are copied out; the command then writes shots\<name>.jpg at full
// size. The same method as the probe's (shown working in game). The callback is unregistered in Shutdown, before
// the DLL goes; registering first unregisters a callback a faulted earlier copy may have left at the same address.
struct Shot {
    int stage = 0;  // 0 idle, 1 asked, 2 copy recorded, 3 fence signalled, 4 pixels ready
    int frames = 0;
    ID3D12Resource* readback = nullptr;
    UINT64 readbackSize = 0;
    ID3D12Fence* fence = nullptr;
    UINT64 fenceValue = 0;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT width = 0, height = 0;
    DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;
    std::vector<std::uint32_t> pixels;  // 0xAARRGGBB
    std::string error;
};
CRITICAL_SECTION g_shotLock;
Shot g_shot;
bool g_presentOn = false;
ULONG_PTR g_gdiplus = 0;

void ConvertRow(const std::uint8_t* row, std::uint32_t* out, UINT width, DXGI_FORMAT f) {
    for (UINT x = 0; x < width; ++x) {
        std::uint32_t v;
        switch (f) {
        case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_UNORM:
            std::memcpy(&v, row + x * 4, 4);
            out[x] = v | 0xFF000000u;
            break;
        case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
            std::memcpy(&v, row + x * 4, 4);
            out[x] = 0xFF000000u | ((v & 0xFF) << 16) | (v & 0xFF00) | ((v >> 16) & 0xFF);
            break;
        case DXGI_FORMAT_R10G10B10A2_UNORM:
            std::memcpy(&v, row + x * 4, 4);
            out[x] = 0xFF000000u | (((v >> 2) & 0xFF) << 16) | (((v >> 12) & 0xFF) << 8) | ((v >> 22) & 0xFF);
            break;
        default:
            out[x] = 0xFF000000u;
            break;
        }
    }
}

volatile LONG g_bbW = 0, g_bbH = 0;  // the back buffer's size, from every present (the HUD draws on its pixel grid)

void PresentCb(const hcv_present_info* info, void*) {
    if (!info || info->struct_size < sizeof(hcv_present_info)) return;
    g_bbW = static_cast<LONG>(info->width), g_bbH = static_cast<LONG>(info->height);
    EnterCriticalSection(&g_shotLock);
    Shot& s = g_shot;
    auto* device = static_cast<ID3D12Device*>(info->device);
    auto* queue = static_cast<ID3D12CommandQueue*>(info->queue);
    if (s.stage == 1) {
        auto* sc = static_cast<IDXGISwapChain3*>(info->swap_chain);
        auto* cl = static_cast<ID3D12GraphicsCommandList*>(info->command_list);
        ID3D12Resource* bb = nullptr;
        s.error.clear();
        if (!sc || !cl || !device || FAILED(sc->GetBuffer(info->back_buffer_index, IID_PPV_ARGS(&bb)))) {
            s.error = "no back buffer";
        } else {
            D3D12_RESOURCE_DESC d = bb->GetDesc();
            UINT64 total = 0;
            device->GetCopyableFootprints(&d, 0, 1, 0, &s.fp, nullptr, nullptr, &total);
            if (!s.readback || s.readbackSize < total) {
                if (s.readback) s.readback->Release();
                s.readback = nullptr;
                D3D12_HEAP_PROPERTIES hp{};
                hp.Type = D3D12_HEAP_TYPE_READBACK;
                D3D12_RESOURCE_DESC rd{};
                rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
                rd.Width = total;
                rd.Height = 1;
                rd.DepthOrArraySize = 1;
                rd.MipLevels = 1;
                rd.SampleDesc.Count = 1;
                rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
                if (FAILED(device->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                           IID_PPV_ARGS(&s.readback))))
                    s.readback = nullptr;
                s.readbackSize = s.readback ? total : 0;
            }
            if (!s.fence && FAILED(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&s.fence)))) s.fence = nullptr;
            if (!s.readback || !s.fence) {
                s.error = "no readback buffer or fence";
            } else {
                D3D12_RESOURCE_BARRIER b{};
                b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b.Transition.pResource = bb;
                b.Transition.Subresource = 0;
                b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                cl->ResourceBarrier(1, &b);
                D3D12_TEXTURE_COPY_LOCATION dst{}, src{};
                dst.pResource = s.readback;
                dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                dst.PlacedFootprint = s.fp;
                src.pResource = bb;
                src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                src.SubresourceIndex = 0;
                cl->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
                std::swap(b.Transition.StateBefore, b.Transition.StateAfter);
                cl->ResourceBarrier(1, &b);
                s.width = static_cast<UINT>(d.Width);
                s.height = d.Height;
                s.format = d.Format;
                s.frames = 0;
                s.stage = 2;
            }
            bb->Release();
        }
        if (!s.error.empty()) s.stage = 0;
    } else if (s.stage == 2) {
        if (++s.frames >= 2 && queue && SUCCEEDED(queue->Signal(s.fence, ++s.fenceValue))) s.stage = 3;
    } else if (s.stage == 3 && s.fence->GetCompletedValue() >= s.fenceValue) {
        void* data = nullptr;
        D3D12_RANGE range{0, static_cast<SIZE_T>(s.readbackSize)};
        if (SUCCEEDED(s.readback->Map(0, &range, &data))) {
            s.pixels.assign(static_cast<std::size_t>(s.width) * s.height, 0);
            const auto* base = static_cast<const std::uint8_t*>(data) + s.fp.Offset;
            for (UINT y = 0; y < s.height; ++y)
                ConvertRow(base + static_cast<std::size_t>(y) * s.fp.Footprint.RowPitch, s.pixels.data() + static_cast<std::size_t>(y) * s.width,
                           s.width, s.format);
            D3D12_RANGE none{0, 0};
            s.readback->Unmap(0, &none);
            s.stage = 4;
        } else {
            s.error = "map failed";
            s.stage = 0;
        }
    }
    LeaveCriticalSection(&g_shotLock);
}

bool JpegClsid(CLSID& out) {
    UINT n = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&n, &size);
    if (!size) return false;
    std::vector<std::uint8_t> buf(size);
    auto* enc = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(n, size, enc);
    for (UINT i = 0; i < n; ++i)
        if (std::wcscmp(enc[i].MimeType, L"image/jpeg") == 0) { out = enc[i].Clsid; return true; }
    return false;
}

// Takes the next frame and writes shots\<name>.jpg (waits up to 5 s; returns false with a log line on failure).
bool TakeShot(const std::string& rawName) {
    if (!g_presentOn) { Log("shot: no present callback"); return false; }
    std::string name = rawName.empty() ? "shot" : rawName;
    for (char& ch : name)
        if (!std::isalnum(static_cast<unsigned char>(ch)) && ch != '-' && ch != '_' && ch != '.') ch = '_';
    EnterCriticalSection(&g_shotLock);
    g_shot.stage = 1;
    g_shot.error.clear();
    LeaveCriticalSection(&g_shotLock);
    std::vector<std::uint32_t> px;
    UINT w = 0, h = 0;
    for (int i = 0; i < 100; ++i) {
        hcv::wait(50);
        EnterCriticalSection(&g_shotLock);
        int stage = g_shot.stage;
        std::string err = g_shot.error;
        if (stage == 4) {
            px.swap(g_shot.pixels);
            w = g_shot.width;
            h = g_shot.height;
            g_shot.stage = 0;
        }
        LeaveCriticalSection(&g_shotLock);
        if (stage == 4) break;
        if (stage == 0 && !err.empty()) { Log("shot %s: %s", name.c_str(), err.c_str()); return false; }
    }
    if (px.empty()) { Log("shot %s: no frame within 5 s", name.c_str()); return false; }
    std::string dir = g_dir + "shots\\";
    CreateDirectoryA(dir.c_str(), nullptr);
    std::string path = dir + name + ".jpg";
    CLSID jpeg;
    bool ok = false;
    if (JpegClsid(jpeg)) {
        Gdiplus::Bitmap bmp(static_cast<INT>(w), static_cast<INT>(h), static_cast<INT>(w * 4), PixelFormat32bppRGB, reinterpret_cast<BYTE*>(px.data()));
        std::wstring wpath(path.begin(), path.end());
        Gdiplus::EncoderParameters ep;
        ULONG quality = 90;
        ep.Count = 1;
        ep.Parameter[0].Guid = Gdiplus::EncoderQuality;
        ep.Parameter[0].Type = Gdiplus::EncoderParameterValueTypeLong;
        ep.Parameter[0].NumberOfValues = 1;
        ep.Parameter[0].Value = &quality;
        ok = bmp.Save(wpath.c_str(), &jpeg, &ep) == Gdiplus::Ok;
    }
    Log("shot %s: %s (%ux%u)", path.c_str(), ok ? "saved" : "NOT saved", w, h);
    return ok;
}

void StartShots() {
    InitializeCriticalSection(&g_shotLock);
    Gdiplus::GdiplusStartupInput in;
    Gdiplus::GdiplusStartup(&g_gdiplus, &in, nullptr);
    const hcv_api* a = hcv::api();
    if (HCV_API_HAS(a, present_register) && a->present_register && a->present_unregister) {
        a->present_unregister(&PresentCb, nullptr);  // a faulted earlier copy loaded at the same address
        g_presentOn = a->present_register(&PresentCb, nullptr) == HCV_OK;
    }
    Log("screenshots: %s", g_presentOn ? "on" : "off");
}

void StopShots() {
    const hcv_api* a = hcv::api();
    if (g_presentOn && HCV_API_HAS(a, present_unregister) && a->present_unregister) a->present_unregister(&PresentCb, nullptr);
    g_presentOn = false;
    // The readback buffer and fence are left alone: the GPU may still use them; a few MB per reload at most.
    if (g_gdiplus) Gdiplus::GdiplusShutdown(g_gdiplus);
    g_gdiplus = 0;
}
