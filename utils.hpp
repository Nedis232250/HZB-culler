#pragma once
#define NOMINMAX
#include <windows.h>
#include <iostream>
#include <vector>
#include <consoleapi.h>
#include <fstream>
#include <string>
#include <cmath>
#include <DirectXMath.h>
#include <algorithm>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <limits>
#include <thread>
#include <cstring>
#include <wrl/client.h>
#include <d3d11.h>

using high_resolution_clock = std::chrono::time_point<std::chrono::high_resolution_clock>;
using namespace Microsoft::WRL;

struct downscale_return_structure {
    std::string shader_string;
    unsigned int dispatchx;
    unsigned int dispatchy;
};

struct FPSReturn {
    bool second;
    unsigned long long frames_passed;
    double seconds_passed;
};

static ComPtr<ID3DBlob> compile_shader(const std::string& src, const char* target, const char* name) {
    ComPtr<ID3DBlob> blob, err;
    HRESULT hr = D3DCompile(src.c_str(), src.size(), name, nullptr, nullptr, "main", target,
        D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &err);
    if (FAILED(hr)) {
        const char* msg = err ? static_cast<const char*>(err->GetBufferPointer()) : "unknown error";
        OutputDebugStringA(msg);
        std::cout << "[" << name << "] compile failed:\n" << msg << "\n";
        return nullptr;
    }
    return blob;
}

// AI Generated boilerplate
void attach_console() {
    if (AllocConsole()) {
        FILE* file;
        freopen_s(&file, "CONOUT$", "w", stdout);
        freopen_s(&file, "CONIN$", "r", stdin);
    }
}

//
// Pray to god this doesn't have any undefined behavior because I have zero idea how this works
// 
// AI Generated boilerplate
int find_cores() {
    DWORD bytes = 0;

    // 1. First call with a null pointer to let Windows tell us the exact size required
    if (!GetLogicalProcessorInformation(nullptr, &bytes)) {
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER) {
            return -1; // An unexpected native error occurred
        }
    }

    // 2. Mathematically calculate exactly how many elements to allocate
    size_t required_elements = bytes / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);
    std::vector<SYSTEM_LOGICAL_PROCESSOR_INFORMATION> buffer(required_elements);

    // 3. Second call with the perfectly sized buffer
    if (!GetLogicalProcessorInformation(buffer.data(), &bytes)) {
        return -1; // API failed unexpectedly
    }

    // 4. Count the physical cores securely within vector bounds
    int physical_cores = 0;
    size_t actual_elements = bytes / sizeof(SYSTEM_LOGICAL_PROCESSOR_INFORMATION);

    for (size_t i = 0; i < actual_elements; ++i) {
        if (buffer.at(i).Relationship == RelationProcessorCore) {
            physical_cores++;
        }
    }

    return physical_cores;
}

//
// Pray to god this doesn't have any undefined behavior because I have zero idea how this works
// 
// # Of dev hours wasted trying to find out what this function means: 1
// Nedis232: 1 hour.
//
// (update this count)
//
// AI Generated boilerplate
std::vector<float> read_f32_file(const std::string& filename, unsigned int count, unsigned int kThreads) {
    if (kThreads == 0) {
        kThreads = static_cast<unsigned int>(find_cores());
        if (kThreads == 0) kThreads = 4;
    }

    // Multiply in size_t so large counts don't overflow unsigned int
    const std::size_t total = static_cast<std::size_t>(count) * 21u;
    std::vector<float> out(total);
    if (total == 0) return out;

    // Make sure the file exists and holds enough floats
    {
        std::ifstream probe(filename, std::ios::binary | std::ios::ate);
        if (!probe) throw std::runtime_error("read_f32_file: cannot open " + filename);
        const std::uint64_t fileBytes = static_cast<std::uint64_t>(probe.tellg());
        const std::uint64_t needBytes = static_cast<std::uint64_t>(total) * sizeof(float);
        if (fileBytes < needBytes)
            throw std::runtime_error("read_f32_file: " + filename + " has " +
                std::to_string(fileBytes / sizeof(float)) + " floats, but " +
                std::to_string(total) + " were requested");
    }

    // Don't use more threads than there is work for (at least ~64K floats per thread)
    const std::size_t minPerThread = 1u << 16;
    const std::size_t maxUseful = std::max<std::size_t>(1, total / minPerThread);
    const unsigned int nThreads = static_cast<unsigned int>(std::min<std::size_t>(kThreads, maxUseful));

    // File is little-endian; swap bytes only on a big-endian machine
    const std::uint32_t one = 1;
    unsigned char firstByte;
    std::memcpy(&firstByte, &one, 1);
    const bool needSwap = (firstByte != 1);

    std::vector<char> failed(nThreads, 0); // char, not bool: vector<bool> isn't thread-safe per element

    auto worker = [&](unsigned int t) {
        // Split evenly; the first (total % nThreads) chunks get one extra float
        const std::size_t base = total / nThreads, extra = total % nThreads;
        const std::size_t begin = t * base + std::min<std::size_t>(t, extra);
        const std::size_t len = base + (t < extra ? 1 : 0);

        std::ifstream in(filename, std::ios::binary); // each thread gets its own stream
        if (!in) { failed[t] = 1; return; }
        in.seekg(static_cast<std::streamoff>(begin * sizeof(float)), std::ios::beg);
        in.read(reinterpret_cast<char*>(out.data() + begin), static_cast<std::streamsize>(len * sizeof(float)));
        if (static_cast<std::size_t>(in.gcount()) != len * sizeof(float)) { failed[t] = 1; return; }

        if (needSwap) {
            float* p = out.data() + begin;
            for (std::size_t i = 0; i < len; ++i) {
                std::uint32_t u;
                std::memcpy(&u, &p[i], 4);
                u = (u >> 24) | ((u >> 8) & 0x0000FF00u) | ((u << 8) & 0x00FF0000u) | (u << 24);
                std::memcpy(&p[i], &u, 4);
            }
        }
        };

    if (nThreads == 1) {
        worker(0);
    }
    else {
        std::vector<std::thread> pool;
        pool.reserve(nThreads);
        for (unsigned int t = 0; t < nThreads; ++t) pool.emplace_back(worker, t);
        for (auto& th : pool) th.join();
    }

    for (unsigned int t = 0; t < nThreads; ++t)
        if (failed[t]) throw std::runtime_error("read_f32_file: read failed in " + filename);

    return out;
}

//
// NOT BF16
//
// AI Generated boilerplate
uint32_t pack_float2_to_half2(float a, float b) {
    auto to_f16 = [](float f) -> uint16_t {
        uint32_t x;
        memcpy(&x, &f, sizeof(x));

        uint16_t sign = static_cast<uint16_t>((x >> 31) << 15);
        uint16_t mantissa = static_cast<uint16_t>((x & 0x7FFFFF) >> 13);
        int32_t  exp = ((x >> 23) & 0xFF) - 127 + 15;

        if (exp <= 0)  return sign;           // underflow → ±0
        if (exp >= 31) return sign | 0x7C00;  // overflow  → ±inf

        return sign | (uint16_t)(exp << 10) | mantissa;
        };

    uint16_t ha = to_f16(a);
    uint16_t hb = to_f16(b);

    return ((uint32_t)hb << 16) | ha;
}

// AI Generated boilerplate
uint32_t pack_rgba_to_argb(float r, float g, float b, float a) {
    uint8_t ri = (uint8_t)(r * 255.0f + 0.5f);
    uint8_t gi = (uint8_t)(g * 255.0f + 0.5f);
    uint8_t bi = (uint8_t)(b * 255.0f + 0.5f);
    uint8_t ai = (uint8_t)(a * 255.0f + 0.5f);

    return ((uint32_t)ai << 24)
        | ((uint32_t)ri << 16)
        | ((uint32_t)gi << 8)
        | (uint32_t)bi;
}

std::vector<unsigned int> compress_vertices(const std::vector<float>& vertices) {
    std::vector<unsigned int> result;

    for (unsigned int i = 0; i < vertices.size(); i += 7) {
        result.push_back(pack_float2_to_half2(vertices.at(i), vertices.at(i + 1)));
        result.push_back(std::bit_cast<uint32_t>(vertices.at(i + 2)));
        result.push_back(pack_rgba_to_argb(vertices.at(i + 3), vertices.at(i + 4), vertices.at(i + 5), vertices.at(i + 6)));
    }

    return result;
}

std::vector<unsigned int> compress_positions(const std::vector<float>& vertices) {
    constexpr std::size_t floats_per_vertex = 7;
    const std::size_t num_vertices = vertices.size() / floats_per_vertex;

    std::vector<unsigned int> result(num_vertices);

    for (std::size_t i = 0; i < num_vertices; i++) {
        const float* v = vertices.data() + i * floats_per_vertex;
        result[i] = pack_float2_to_half2(v[0], v[1]);
    }

    return result;
}

std::vector<downscale_return_structure> downscale_parser(std::vector<std::string> shader_lines) {
    std::vector<std::vector<std::string>> individual_shader_data;
    std::vector<std::string> temp;

    for (unsigned int i = 0; i < shader_lines.size(); i++) {
        if (shader_lines.at(i) == "[BREAKHERE]") {
            individual_shader_data.push_back(temp);
            temp = {};
            continue;
        }

        temp.push_back(shader_lines.at(i));
    }

    // Split shader data into the shader code and dispatch info

    std::vector<downscale_return_structure> downscale_shader_return;

    for (unsigned int i = 0; i < individual_shader_data.size(); i++) {
        std::string shader_code = "";
        unsigned int dispatchx = 0;
        unsigned int dispatchy = 0;


        for (unsigned int j = 0; j < individual_shader_data.at(i).size(); j++) {
            if (individual_shader_data.at(i).at(j) == "[DISPATCHINFO]") {
                std::string target_info = individual_shader_data.at(i).at(j + 1);
                std::string dispatchx_str = "";
                std::string dispatchy_str = "";
                bool dispatchx_mode = true;

                for (unsigned int k = 1; k < target_info.size(); k++) {
                    if (target_info.at(k) == ']') {
                        break;
                    }

                    if (target_info.at(k) == ',') {
                        dispatchx_mode = false;
                        continue;
                    }

                    if (dispatchx_mode) {
                        dispatchx_str += target_info.at(k);
                        continue;
                    }

                    dispatchy_str += target_info.at(k);
                }

                dispatchx = std::stoi(dispatchx_str);
                dispatchy = std::stoi(dispatchy_str);

                break;
            }

            shader_code += individual_shader_data.at(i).at(j) + "\n";
        }

        downscale_shader_return.push_back({ shader_code, dispatchx, dispatchy });
    }

    return downscale_shader_return;
}

class FPSCounter {
private:
    high_resolution_clock now;
    unsigned long long frame_counter = 0;
public:
    FPSCounter() {
        now = std::chrono::high_resolution_clock::now();
    }

    FPSReturn check_fps() {
        frame_counter++;
        high_resolution_clock later = std::chrono::high_resolution_clock::now();
        FPSReturn return_fps = { false, 0 };
        double count = std::chrono::duration<double, std::milli>(later - now).count();
        if (std::chrono::duration<double, std::milli>(count).count() >= 1000.0f) {
            now = later;
            return_fps = { true, frame_counter, count };
            frame_counter = 0;
        }

        return return_fps;
    }
};

void send_message(MSG msg) {
    while (PeekMessageW(&msg, 0, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

void create_wndclass(LPCWSTR lp_class_name, WNDPROC w_proc) {
    WNDCLASS w_class = {};
    w_class.lpszClassName = lp_class_name;
    w_class.lpfnWndProc = w_proc;

    RegisterClassW(&w_class);
}

template<typename T> void release_all_ComPtr(std::vector<ComPtr<T>> ComPtr_to_release) {
    for (auto& el : ComPtr_to_release) {
        if (el) el->Release();
    }
}

// AI Generated boilerplate
std::vector<unsigned int> client_dimensions(HWND window) {
    RECT rect;
    if (GetClientRect(window, &rect)) {
        // For a client rect, rect.left and rect.top are always 0
        return { static_cast<unsigned int>(rect.right), static_cast<unsigned int>(rect.bottom) };
    }
}

struct swapchain_return {
    ComPtr<IDXGISwapChain> swpachain;
    ComPtr<ID3D11RenderTargetView> RTV;
};

swapchain_return create_swapchain(unsigned int width, unsigned int height, HWND window, ComPtr<IDXGIFactory> factory, ComPtr<ID3D11Device> device) {
    ComPtr<IDXGISwapChain> swapchain;
    DXGI_SWAP_CHAIN_DESC sc_desc = {};
    sc_desc.BufferCount = 2;
    sc_desc.BufferDesc.Width = width;
    sc_desc.BufferDesc.Height = height;
    sc_desc.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    sc_desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sc_desc.OutputWindow = window;
    sc_desc.SampleDesc.Count = 1;
    sc_desc.Windowed = TRUE;
    sc_desc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
    sc_desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;

    factory->CreateSwapChain(device.Get(), &sc_desc, &swapchain);

    ComPtr<ID3D11RenderTargetView> RTV;
    ComPtr<ID3D11Texture2D> back_buffer;
    swapchain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    device->CreateRenderTargetView(back_buffer.Get(), nullptr, &RTV);

    return { swapchain, RTV };
}

struct DSV_return {
    ComPtr<ID3D11Texture2D> DSV_tex;
    ComPtr<ID3D11DepthStencilView> DSV;
};

DSV_return create_DSV(unsigned int width, unsigned int height, ComPtr<ID3D11Device> device) {
    ComPtr<ID3D11Texture2D> DSV_tex;
    D3D11_TEXTURE2D_DESC DSV_tex_desc = {};
    DSV_tex_desc.Format = DXGI_FORMAT_R32_TYPELESS;
    DSV_tex_desc.ArraySize = 1;
    DSV_tex_desc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    DSV_tex_desc.CPUAccessFlags = 0;
    DSV_tex_desc.Height = height;
    DSV_tex_desc.MipLevels = 1;
    DSV_tex_desc.MiscFlags = 0;
    DSV_tex_desc.SampleDesc.Count = 1;
    DSV_tex_desc.SampleDesc.Quality = 0;
    DSV_tex_desc.Usage = D3D11_USAGE_DEFAULT;
    DSV_tex_desc.Width = width;

    device->CreateTexture2D(&DSV_tex_desc, nullptr, &DSV_tex);

    ComPtr<ID3D11DepthStencilView> DSV;
    D3D11_DEPTH_STENCIL_VIEW_DESC DSV_desc = {};
    DSV_desc.Flags = 0;
    DSV_desc.Format = DXGI_FORMAT_D32_FLOAT;
    DSV_desc.Texture2D.MipSlice = 0;
    DSV_desc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

    device->CreateDepthStencilView(DSV_tex.Get(), &DSV_desc, &DSV);

    return { DSV_tex, DSV };
}

struct HIZ_mip_textures_views_return {
    ComPtr<ID3D11Texture2D> HIZ_buffer_texture;
    ComPtr<ID3D11Texture2D> HIZ_buffer_texture_B;
    std::vector<ComPtr<ID3D11ShaderResourceView>> HIZ_buffer_texture_SRVs;
    std::vector<ComPtr<ID3D11UnorderedAccessView>> HIZ_buffer_texture_UAVs_B;
    ComPtr<ID3D11ShaderResourceView> HIZ_full_SRV;
};

HIZ_mip_textures_views_return generate_HIZ_mips(unsigned int width, unsigned int height, unsigned int num_mips, ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> ctx) {
    ComPtr<ID3D11Texture2D> HIZ_buffer_texture;
    D3D11_TEXTURE2D_DESC HIZ_buffer_texture_desc = {};
    HIZ_buffer_texture_desc.Format = DXGI_FORMAT_R32_FLOAT;
    HIZ_buffer_texture_desc.ArraySize = 1;
    HIZ_buffer_texture_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
    HIZ_buffer_texture_desc.CPUAccessFlags = 0;
    HIZ_buffer_texture_desc.Height = height;
    HIZ_buffer_texture_desc.MipLevels = num_mips;
    HIZ_buffer_texture_desc.MiscFlags = 0;
    HIZ_buffer_texture_desc.SampleDesc.Count = 1;
    HIZ_buffer_texture_desc.SampleDesc.Quality = 0;
    HIZ_buffer_texture_desc.Usage = D3D11_USAGE_DEFAULT;
    HIZ_buffer_texture_desc.Width = width;

    device->CreateTexture2D(&HIZ_buffer_texture_desc, nullptr, &HIZ_buffer_texture);
    ComPtr<ID3D11Texture2D> HIZ_buffer_texture_B;
    device->CreateTexture2D(&HIZ_buffer_texture_desc, nullptr, &HIZ_buffer_texture_B);

    std::vector<ComPtr<ID3D11ShaderResourceView>> HIZ_buffer_texture_SRVs(num_mips);
    std::vector<ComPtr<ID3D11UnorderedAccessView>> HIZ_buffer_texture_UAVs_B(num_mips);

    for (unsigned int i = 0; i < num_mips; i++) {
        D3D11_UNORDERED_ACCESS_VIEW_DESC HIZ_buffer_texture_UAVi = {};
        HIZ_buffer_texture_UAVi.Format = DXGI_FORMAT_R32_FLOAT;
        HIZ_buffer_texture_UAVi.Texture2D.MipSlice = i;
        HIZ_buffer_texture_UAVi.ViewDimension = D3D11_UAV_DIMENSION_TEXTURE2D;

        device->CreateUnorderedAccessView(HIZ_buffer_texture_B.Get(), &HIZ_buffer_texture_UAVi, &HIZ_buffer_texture_UAVs_B.at(i));

        D3D11_SHADER_RESOURCE_VIEW_DESC HIZ_buffer_texture_SRVi = {};
        HIZ_buffer_texture_SRVi.Format = DXGI_FORMAT_R32_FLOAT;
        HIZ_buffer_texture_SRVi.Texture2D.MipLevels = 1;
        HIZ_buffer_texture_SRVi.Texture2D.MostDetailedMip = i;
        HIZ_buffer_texture_SRVi.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;

        device->CreateShaderResourceView(HIZ_buffer_texture.Get(), &HIZ_buffer_texture_SRVi, &HIZ_buffer_texture_SRVs.at(i));
    }

    float clear_val[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    for (unsigned int i = 0; i < num_mips; i++) {
        ctx->ClearUnorderedAccessViewFloat(HIZ_buffer_texture_UAVs_B.at(i).Get(), clear_val);
    }

    ComPtr<ID3D11ShaderResourceView> HIZ_full_SRV;
    D3D11_SHADER_RESOURCE_VIEW_DESC full_srv_desc = {};
    full_srv_desc.Format = DXGI_FORMAT_R32_FLOAT;
    full_srv_desc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    full_srv_desc.Texture2D.MostDetailedMip = 0;
    full_srv_desc.Texture2D.MipLevels = num_mips;

    device->CreateShaderResourceView(HIZ_buffer_texture.Get(), &full_srv_desc, &HIZ_full_SRV);

    return { HIZ_buffer_texture, HIZ_buffer_texture_B, HIZ_buffer_texture_SRVs, HIZ_buffer_texture_UAVs_B, HIZ_full_SRV };
}


struct shader_return {
    ComPtr<ID3D11ComputeShader> cull_shader;
    ComPtr<ID3D11ComputeShader> occluder_shader;
    std::vector<ComPtr<ID3D11ComputeShader>> shaders;
};

shader_return generate_shaders(ComPtr<ID3D11Device> device, std::vector<downscale_return_structure> shader_data, bool debug, std::string transformations) {
    std::string cull_src = R"(
        struct triangles_input {
            uint minxy;
            uint maxxy;
            float minz;
        };

		Texture2D<float> input_tex : register(t0);
		StructuredBuffer<triangles_input> vertices : register(t1);
		AppendStructuredBuffer<uint> cull_result : register(u0);
		cbuffer dimensions : register(b0) {
			uint dwidth;
			uint dheight;
		}

		float2 unpack_uint_to_2float16(uint packed) {
			float2 unpacked;
			unpacked.x = f16tof32(packed & 0xFFFF);
			unpacked.y = f16tof32(packed >> 16);
			return unpacked;
		}

		float2 ndc_to_uv(float2 ndc) {
			return ndc * float2(0.5f, -0.5f) + 0.5f; // [-1,1] -> [0,1]
		})" + transformations + R"(

		[numthreads(128, 1, 1)]
		void main(uint3 threadID : SV_DispatchThreadID) {
			uint ID = threadID.x;
            float hzb_max;

			// The dispatch rounds up to a multiple of 128, so skip threads past the last triangle
			uint num_uints, stride;
			vertices.GetDimensions(num_uints, stride);
			if (ID >= num_uints) return;
            triangles_input data = vertices[ID];
            
            float2 minxy = ndc_to_uv(transform(float3(unpack_uint_to_2float16(data.minxy), 1.0f)).xy);
			float minx = minxy.x;
			float miny = minxy.y;
			uint width = dwidth;
			uint height = dheight;
            float2 maxxy = ndc_to_uv(transform(float3(unpack_uint_to_2float16(data.maxxy), 1.0f)).xy);
			float rect_w = (maxxy.x - minx) * width;
			float rect_h = (maxxy.y - miny) * height;

			// rect is at most 1 texel at this mip, so a 2x2 footprint always covers it
            uint mip_level_to_sample = (uint)ceil(log2(max(max(rect_w, rect_h), 1.0f)));            
            if (mip_level_to_sample < 3) {
                // mip 0, 1 or 2 requested: test against mip 3 (each texel = max depth of an 8x8 pixel block)
                const int mip = 3;
                uint max_x_idx = ((width  + 7) >> 3) - 1;   // mip 3 size = ceil(width / 8)
                uint max_y_idx = ((height + 7) >> 3) - 1;

                uint2 base = uint2(minx * width * 0.125f, miny * height * 0.125f);

                uint2 bl = min(base, uint2(max_x_idx, max_y_idx));
                uint2 br = uint2(min(bl.x + 1, max_x_idx), bl.y);
                uint2 tl = uint2(bl.x, min(bl.y + 1, max_y_idx));
                uint2 tr = uint2(br.x, tl.y);

                hzb_max = max(max(input_tex.Load(int3(bl, mip)), input_tex.Load(int3(br, mip))),
                              max(input_tex.Load(int3(tl, mip)), input_tex.Load(int3(tr, mip))));
            } else {
			    float dimension_scaling = 1.0f / (float)(1 << mip_level_to_sample);

			    uint max_x_idx = (uint)(width * dimension_scaling) - 1;
			    uint max_y_idx = (uint)(height * dimension_scaling) - 1;

			    uint2 base_coords = uint2((uint)(minx * width * dimension_scaling), (uint)(miny * height * dimension_scaling));
			    uint2 bottom_left_coords  = clamp(base_coords, uint2(0, 0), uint2(max_x_idx, max_y_idx));
			    uint2 bottom_right_coords = uint2(clamp(bottom_left_coords.x + 1, 0, max_x_idx), bottom_left_coords.y);
			    uint2 top_left_coords     = uint2(bottom_left_coords.x, clamp(bottom_left_coords.y + 1, 0, max_y_idx));
			    uint2 top_right_coords    = uint2(clamp(bottom_left_coords.x + 1, 0, max_x_idx), clamp(bottom_left_coords.y + 1, 0, max_y_idx));

			    float bottom_left_depth  = input_tex.Load(int3(bottom_left_coords,  mip_level_to_sample));
			    float bottom_right_depth = input_tex.Load(int3(bottom_right_coords, mip_level_to_sample));
			    float top_left_depth     = input_tex.Load(int3(top_left_coords,     mip_level_to_sample));
			    float top_right_depth    = input_tex.Load(int3(top_right_coords,    mip_level_to_sample));

			    // Farthest occluder depth anywhere in the footprint (upper bound on D(p))
			    hzb_max = max(max(bottom_left_depth, bottom_right_depth), max(top_left_depth, top_right_depth));
            }

			// Nearest point of the triangle (depth is affine with w = 1, so the minimum is at a vertex)
			float tri_near_z = data.minz;

			// Keep the triangle if any part of it could be in front of the occluders
			if (tri_near_z <= hzb_max) {
				cull_result.Append(ID);
			}
		}
	)";

    std::string occluder_src = R"(
		StructuredBuffer<uint3> vertices : register(t0);
		AppendStructuredBuffer<uint> occluder_result : register(u0);

		float2 unpack_uint_to_2float16(uint packed) {
			float2 unpacked;
			unpacked.x = f16tof32(packed & 0xFFFF);
			unpacked.y = f16tof32(packed >> 16);
			return unpacked;
		}

		float2 ndc_to_uv(float2 ndc) {
			return ndc * float2(0.5f, -0.5f) + 0.5f; // [-1,1] → [0,1]
		}

		float distance(float2 xy1, float2 xy2) {
			float x_dist = xy1.x - xy2.x;
			float y_dist = xy1.y - xy2.y;
			return sqrt(x_dist * x_dist + y_dist * y_dist);
		}

		float shoelace(float2 v1, float2 v2, float2 v3) {
			return 0.5 * abs((v2.x - v1.x) * (v3.y - v1.y) - (v3.x - v1.x) * (v2.y - v1.y));
		})" + transformations + R"(
		[numthreads(128, 1, 1)]
		void main(uint3 threadID : SV_DispatchThreadID, uint3 groupID : SV_GroupID, uint3 group_threadID : SV_GroupThreadID) {
			uint ID = threadID.x;

            uint3 data = vertices[ID];
			float2 xy = ndc_to_uv(transform(float3(unpack_uint_to_2float16(data.x), 1.0f)).xy);
			float2 xy2 = ndc_to_uv(transform(float3(unpack_uint_to_2float16(data.y), 1.0f)).xy);
			float2 xy3 = ndc_to_uv(transform(float3(unpack_uint_to_2float16(data.z), 1.0f)).xy);

			float minx = min(min(xy.x, xy2.x), xy3.x);
			float miny = min(min(xy.y, xy2.y), xy3.y);
			float maxx = max(max(xy.x, xy2.x), xy3.x);
			float maxy = max(max(xy.y, xy2.y), xy3.y);

			float width = maxx - minx;
			float height = maxy - miny;

			float perimiter = distance(xy.xy, xy2.xy) + distance(xy2.xy, xy3.xy) + distance(xy3.xy, xy.xy);
			float area = shoelace(xy.xy, xy2.xy, xy3.xy);

			float score = pow(area, 2) / perimiter;
	
			//occluder_result.Append(ID);
			if (score > 0.00000084197) {
				occluder_result.Append(ID);
			}
		}
	)";

    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11ComputeShader> cull_shader;
    ComPtr<ID3D11VertexShader> nocull_vs;
    ComPtr<ID3D11ComputeShader> occluder_shader;
    ComPtr<ID3DBlob> shader_blob;
    ComPtr<ID3DBlob> error_blob;

    unsigned int compile_flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;

    if (debug) {
        compile_flags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
    }

    shader_blob = compile_shader(cull_src, "cs_5_0", "Cull Shader");
    device->CreateComputeShader(shader_blob.Get()->GetBufferPointer(), shader_blob.Get()->GetBufferSize(), nullptr, &cull_shader);
    shader_blob = compile_shader(occluder_src, "cs_5_0", "Occluder Shader");
    device->CreateComputeShader(shader_blob.Get()->GetBufferPointer(), shader_blob.Get()->GetBufferSize(), nullptr, &occluder_shader);

    std::vector<ComPtr<ID3D11ComputeShader>> shaders(shader_data.size());
    for (unsigned int i = 0; i < shader_data.size(); i++) {
        std::string name = "Downsample shader #" + std::to_string(i);
        shader_blob = compile_shader(shader_data.at(i).shader_string, "cs_5_0", name.c_str());
        device->CreateComputeShader(shader_blob.Get()->GetBufferPointer(), shader_blob.Get()->GetBufferSize(), nullptr, &shaders.at(i));
    }

    return { cull_shader, occluder_shader, shaders };
}

std::vector<std::string> generate_downscale_shader_lines(unsigned int width, unsigned int height) {
    std::vector<std::string> script_lines = {};

    for (unsigned int x = 1; x < ceil(log2(min(width, height))); x++) {
        std::vector<unsigned int> outputres = { unsigned int(ceil(width / pow(2, x))), unsigned int(ceil(height / pow(2, x))) };
        unsigned int numthreadsx = 0;
        unsigned int numthreadsy = 0;

        if (outputres.at(0) % 32 == 0) {
            numthreadsx = 32;
        } else {
            for (unsigned int i = 1; i < 6; i++) {
                if (unsigned int(unsigned int(outputres.at(0)) % unsigned int(pow(2, i))) != 0) {
                    numthreadsx = unsigned int(pow(2, i - 1));
                    break;
                }
            }
        }

        if (outputres.at(1) % 32 == 0) {
            numthreadsy = 32;
        } else {
            for (unsigned int i = 1; i < 6; i++) {
                if (unsigned int(unsigned int(outputres.at(1)) % unsigned int(pow(2, i))) != 0) {
                    numthreadsy = int(pow(2, i - 1));
                    break;
                }
            }
        }

        script_lines.push_back("Texture2D<float> mip_src_tex : register(t0);");
        script_lines.push_back("RWTexture2D<float> mip_dst_tex : register(u0);");
        script_lines.push_back("[numthreads(" + std::to_string(numthreadsx) + ", " + std::to_string(numthreadsy) + ", 1)]");
        script_lines.push_back("void main(uint3 groupID : SV_GroupID, uint3 threadID : SV_GroupThreadID) {");
        script_lines.push_back("int2 src_xy = int2(groupID.x * " + std::to_string(numthreadsx) + " + threadID.x, groupID.y * " + std::to_string(numthreadsy) + " + threadID.y);");
        script_lines.push_back("int2 src_xy_scale = src_xy * 2;");
        script_lines.push_back("float a = mip_src_tex[src_xy_scale + int2(0, 0)];");
        script_lines.push_back("float b = mip_src_tex[src_xy_scale + int2(1, 0)];");
        script_lines.push_back("float c = mip_src_tex[src_xy_scale + int2(0, 1)];");
        script_lines.push_back("float d = mip_src_tex[src_xy_scale + int2(1, 1)];");
        script_lines.push_back("mip_dst_tex[src_xy] = max(max(a, b), max(c, d));");
        script_lines.push_back("}");
        script_lines.push_back("[DISPATCHINFO]");
        script_lines.push_back("[" + std::to_string(unsigned int(width / numthreadsx / pow(2, x))) + ", " + std::to_string(unsigned int(height / numthreadsy / pow(2, x))) + "]");
        script_lines.push_back("[BREAKHERE]");
    }

    return script_lines;
}

ComPtr<ID3D11Buffer> dimensions_buffer_create_tool(void* data, ComPtr<ID3D11Device> device) {
    ComPtr<ID3D11Buffer> dimensions_buffer;
    D3D11_BUFFER_DESC dimensions_buffer_desc = {};
    dimensions_buffer_desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    dimensions_buffer_desc.ByteWidth = 4 * sizeof(unsigned int);
    dimensions_buffer_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    dimensions_buffer_desc.MiscFlags = 0;
    dimensions_buffer_desc.StructureByteStride = 0;
    dimensions_buffer_desc.Usage = D3D11_USAGE_DYNAMIC;

    D3D11_SUBRESOURCE_DATA buffer_data = {};
    buffer_data.pSysMem = data;

    device->CreateBuffer(&dimensions_buffer_desc, &buffer_data, &dimensions_buffer);

    return dimensions_buffer;
}

ComPtr<ID3D11Buffer> create_indirect_buf(unsigned int num_triangles, ComPtr<ID3D11Device> device, ComPtr<ID3D11DeviceContext> ctx) {
    ComPtr<ID3D11Buffer> indirect_buf;
    D3D11_BUFFER_DESC indirect_buf_desc = {};
    indirect_buf_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
    indirect_buf_desc.ByteWidth = sizeof(unsigned int) * 4;
    indirect_buf_desc.CPUAccessFlags = 0;
    indirect_buf_desc.MiscFlags = D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS;
    indirect_buf_desc.StructureByteStride = sizeof(unsigned int);

    device->CreateBuffer(&indirect_buf_desc, nullptr, &indirect_buf);
    unsigned int init[4] = { 3, num_triangles, 0, 0 };
    ctx->UpdateSubresource(indirect_buf.Get(), 0, nullptr, init, 0, 0);

    return indirect_buf;
}

struct status_buffer_return {
    ComPtr<ID3D11Buffer> status_buffer;
    ComPtr<ID3D11UnorderedAccessView> status_buffer_UAV;
    ComPtr<ID3D11ShaderResourceView> status_buffer_SRV;
};

status_buffer_return create_status_buffer(unsigned int element_width, unsigned int num_elements, ComPtr<ID3D11Device> device) {
    ComPtr<ID3D11Buffer> status_buffer;
    D3D11_BUFFER_DESC status_buffer_desc = {};
    status_buffer_desc.BindFlags = D3D11_BIND_UNORDERED_ACCESS | D3D11_BIND_SHADER_RESOURCE;
    status_buffer_desc.ByteWidth = element_width * num_elements;
    status_buffer_desc.CPUAccessFlags = 0;
    status_buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    status_buffer_desc.StructureByteStride = element_width;
    status_buffer_desc.Usage = D3D11_USAGE_DEFAULT;

    device->CreateBuffer(&status_buffer_desc, nullptr, &status_buffer);

    ComPtr<ID3D11UnorderedAccessView> status_buffer_UAV;
    D3D11_UNORDERED_ACCESS_VIEW_DESC status_buffer_UAV_desc = {};
    status_buffer_UAV_desc.Buffer.FirstElement = 0;
    status_buffer_UAV_desc.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_APPEND;
    status_buffer_UAV_desc.Buffer.NumElements = num_elements;
    status_buffer_UAV_desc.Format = DXGI_FORMAT_UNKNOWN;
    status_buffer_UAV_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;

    device->CreateUnorderedAccessView(status_buffer.Get(), &status_buffer_UAV_desc, &status_buffer_UAV);

    ComPtr<ID3D11ShaderResourceView> status_buffer_SRV;
    D3D11_SHADER_RESOURCE_VIEW_DESC status_buffer_SRV_desc = {};
    status_buffer_SRV_desc.Buffer.ElementWidth = element_width;
    status_buffer_SRV_desc.Buffer.FirstElement = 0;
    status_buffer_SRV_desc.Buffer.NumElements = num_elements;
    status_buffer_SRV_desc.Format = DXGI_FORMAT_UNKNOWN;
    status_buffer_SRV_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;

    device->CreateShaderResourceView(status_buffer.Get(), &status_buffer_SRV_desc, &status_buffer_SRV);

    return { status_buffer, status_buffer_UAV, status_buffer_SRV };
}

#define KILLCOMPTRREF {
#define EXITKILL }

// AI Generated boilerplate
bool is_int(std::string_view str) {
    long long val;
    auto [ptr, ec] = std::from_chars(str.data(), str.data() + str.size(), val);

    // Valid if there are no errors (like overflow) and the whole string was parsed
    return ec == std::errc() && ptr == str.data() + str.size();
}

struct GPUTimer {
    static constexpr UINT FRAMES = 5;

    struct Slot {
        ComPtr<ID3D11Query> disjoint, ts_begin, ts_end;
        bool pending = false;
    };

    Slot   slots[FRAMES];
    UINT   index = 0;
    double cull_ms = 0.0; // GPU time of everything inside cull()

    GPUTimer(ID3D11Device* device) {
        D3D11_QUERY_DESC desc{};
        for (Slot& s : slots) {
            desc.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
            device->CreateQuery(&desc, &s.disjoint);
            desc.Query = D3D11_QUERY_TIMESTAMP;
            device->CreateQuery(&desc, &s.ts_begin);
            device->CreateQuery(&desc, &s.ts_end);
        }
    }

    void begin(ID3D11DeviceContext* ctx) {
        Slot& s = slots[index];
        if (s.pending) { read(ctx, s); s.pending = false; }
        ctx->Begin(s.disjoint.Get());
        ctx->End(s.ts_begin.Get());
    }

    void end(ID3D11DeviceContext* ctx) {
        Slot& s = slots[index];
        ctx->End(s.ts_end.Get());
        ctx->End(s.disjoint.Get());
        s.pending = true;
        index = (index + 1) % FRAMES;
    }

private:
    void read(ID3D11DeviceContext* ctx, Slot& s) {
        const UINT f = D3D11_ASYNC_GETDATA_DONOTFLUSH;
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj{};
        UINT64 t0 = 0, t1 = 0;
        if (ctx->GetData(s.disjoint.Get(), &dj, sizeof(dj), f) != S_OK) return;
        if (ctx->GetData(s.ts_begin.Get(), &t0, sizeof(t0), f) != S_OK) return;
        if (ctx->GetData(s.ts_end.Get(), &t1, sizeof(t1), f) != S_OK) return;
        if (dj.Disjoint || dj.Frequency == 0) return;
        cull_ms = static_cast<double>(t1 - t0) * 1000.0 / static_cast<double>(dj.Frequency);
    }
};

std::string return_nebula() {
    return R"(
				// =====================================================================
				//  "Stained Glass Nebula" pixel shader (integrated-GPU edition)
				//  Inputs used: SV_Position + packed ARGB colour. Nothing else.
				//  No buffers, no UAVs, no SRVs, no cbuffers, no samplers.
				//
				//  Per pixel (once, no supersampling):
				//    - one domain warp: 3 fBm calls x WARP_OCTAVES of value noise
				//    - normal from screen-space derivatives (free, no extra noise)
				//    - 3x3 Voronoi for the glass cells and lead lines
				//    - NEBULA_STEPS-step gyroid glow
				// =====================================================================

				struct VSOutput {
					float4 position : SV_Position;
					uint   color    : TEXCOORD0;
				};

				#define WARP_OCTAVES  24     // 3..5. Each step adds about 25% to the noise cost
				#define NEBULA_STEPS  16     // 4..16. Set to 0 to turn the nebula off
				#define PI   3.14159265
				#define TAU  6.28318531

				// ---------------------------------------------------------------------
				float4 unpackARGB(uint packed) {
					float4 color;
					color.b = float( packed        & 0xFF);
					color.g = float((packed >> 8)  & 0xFF);
					color.r = float((packed >> 16) & 0xFF);
					color.a = float((packed >> 24) & 0xFF);
					return color / 255.0f;
				}

				// ---------------------------------------------------------------------
				//  Hashing: one PCG round per lattice point
				// ---------------------------------------------------------------------
				uint pcg(uint v) {
					uint state = v * 747796405u + 2891336453u;
					uint word  = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
					return (word >> 22u) ^ word;
				}

				uint hashCell(int2 c, uint seed) {
					return pcg(asuint(c.x) * 1597334673u ^ asuint(c.y) * 3812015801u ^ seed);
				}

				float hashI(int2 c, uint seed) {
					return float(hashCell(c, seed)) * (1.0 / 4294967296.0);
				}

				float2 hash2I(int2 c, uint seed) {
					uint h = hashCell(c, seed);
					return float2(float(h & 0xFFFFu), float(h >> 16)) * (1.0 / 65535.0);
				}

				// ---------------------------------------------------------------------
				//  Value noise / fBm / domain warp
				// ---------------------------------------------------------------------
				float vnoise(float2 p, uint seed) {
					int2   i = int2(floor(p));
					float2 f = frac(p);
					float2 u = f * f * (3.0 - 2.0 * f);   // cubic fade (cheaper than quintic)

					float a = hashI(i,              seed);
					float b = hashI(i + int2(1, 0), seed);
					float c = hashI(i + int2(0, 1), seed);
					float d = hashI(i + int2(1, 1), seed);
					return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
				}

				float fbm(float2 p, uint seed) {
					const float2x2 R = float2x2(1.6, 1.2, -1.2, 1.6);   // rotation x2 in one matrix
					float sum = 0.0;
					float amp = 0.5;
					[unroll]
					for (int i = 0; i < WARP_OCTAVES; i++) {
						sum += amp * vnoise(p, seed + (uint)i * 0x632BE5ABu);
						p    = mul(R, p);
						amp *= 0.5;
					}
					return sum * (1.0 / (1.0 - exp2(-WARP_OCTAVES)));   // normalise to roughly 0..1
				}

				// A single warp level: f(p + 4 q(p)), 3 fBm calls (was 5 before, done 3 times)
				float warped(float2 p, uint seed, out float2 q) {
					q = float2(fbm(p,                    seed),
							   fbm(p + float2(5.2, 1.3), seed));
					return fbm(p + 3.5 * q, seed);
				}

				// ---------------------------------------------------------------------
				//  Voronoi 3x3: returns (F1, F2, cell id)
				// ---------------------------------------------------------------------
				float3 voronoi(float2 p, uint seed) {
					int2   n  = int2(floor(p));
					float2 f  = frac(p);
					float  f1 = 8.0, f2 = 8.0, id = 0.0;

					[unroll]
					for (int j = -1; j <= 1; j++) {
						[unroll]
						for (int i = -1; i <= 1; i++) {
							int2   g  = int2(i, j);
							float2 o  = hash2I(n + g, seed);
							float2 d  = float2(g) + o - f;
							float  dd = dot(d, d);
							if (dd < f1)      { f2 = f1; f1 = dd; id = o.x; }
							else if (dd < f2) { f2 = dd; }
						}
					}
					return float3(sqrt(f1), sqrt(f2), id);
				}

				// ---------------------------------------------------------------------
				float3 hueRotate(float3 c, float a) {          // Rodrigues around the grey axis
					const float3 k = 0.57735027;
					float ca = cos(a), sa = sin(a);
					return c * ca + cross(k, c) * sa + k * dot(k, c) * (1.0 - ca);
				}

				// ---------------------------------------------------------------------
				//  Cheap nebula: a few fixed-size steps through a single gyroid
				// ---------------------------------------------------------------------
				float gyroid(float3 p) { return dot(sin(p), cos(p.yzx)); }

				float3 nebula(float2 uv, float3 tint, uint seed) {
					float3 acc = 0.0;
				#if NEBULA_STEPS > 0
					float3 ro = float3(uv * 3.0, float(seed & 255u) * 0.37);
					float3 rd = normalize(float3(uv * 0.6 - 0.3, 1.0));
					const float dt = 6.0 / NEBULA_STEPS;
					[unroll]
					for (int i = 0; i < NEBULA_STEPS; i++) {
						float  t    = (float(i) + 0.5) * dt;
						float  d    = abs(gyroid((ro + rd * t) * 2.0));
						float  dens = exp2(-d * 8.0);
						float3 band = 0.5 + 0.5 * cos(TAU * (t * 0.15 + float3(0.0, 0.33, 0.67)) + d * 4.0);
						acc += dens * band * exp2(-t * 0.25);
					}
					acc *= tint * (2.0 / NEBULA_STEPS);
				#endif
					return acc;
				}

				// ---------------------------------------------------------------------
				float4 main(VSOutput input) : SV_TARGET {
					float3 base = unpackARGB(input.color).rgb;
					uint   seed = pcg(input.color);
					float2 px   = input.position.xy;
					const float SCALE = 0.0035;
					float2 p = px * SCALE;

					// 1. Height field (one warp)
					float2 q;
					float h = warped(p, seed, q);

					// 2. Normal from pixel-quad derivatives instead of two extra warps
					float3 N = normalize(float3(-ddx(h) / SCALE, -ddy(h) / SCALE, 4.0));

					// 3. Stained-glass cells, with lead lines antialiased by fwidth (no supersampling)
					float3 v      = voronoi(p * 7.0 + q * 2.0, seed ^ 0x9E3779B9u);
					float  border = v.y - v.x;
					float  aa     = fwidth(border);
					float  glassMask = smoothstep(0.03 - aa, 0.06 + aa, border);

					// 4. Glass colour
					float3 tint  = max(base, 0.04);
					float3 glass = saturate(hueRotate(tint, (v.z - 0.5) * 2.2 + (h - 0.5) * 2.5));
					glass *= 0.25 + 1.6 * h * h;
					glass += tint * 0.6 * pow(saturate(length(q) * 0.9), 3.0);

					// 5. Nebula behind the glass
					float3 nebTint = lerp(tint, 1.0 - tint, saturate(length(q) - 0.4));
					glass += 1.4 * nebula(p * 1.5 + q * 0.4, nebTint, seed);

					// 6. Lighting
					const float3 L = normalize(float3(-0.45, 0.55, 0.70));
					const float3 H = normalize(L + float3(0.0, 0.0, 1.0));
					float  ndl  = saturate(dot(N, L));
					float  ndh  = saturate(dot(N, H));
					float  fres = 0.04 + 0.96 * pow(1.0 - N.z, 5.0);
					float3 film = 0.5 + 0.5 * cos(TAU * (h * 3.0 + float3(0.0, 0.33, 0.67)));
					float3 lit  = glass * (0.35 + 0.9 * ndl)
								+ (pow(ndh, 90.0) * 2.5 + fres * 0.8) * lerp(1.0, film, 0.75);

					// 7. Lead lines with a bevel highlight
					float  profile = saturate(border / 0.06);
					float  bevel   = sin(profile * PI);
					bevel *= bevel; bevel *= bevel;
					float3 lead    = float3(0.025, 0.025, 0.03) + bevel * (0.08 + 0.35 * ndl) * float3(0.9, 0.95, 1.0);

					float3 col = lerp(lead, lit, glassMask);

					// ACES filmic tonemap + dither
					col  = saturate((col * (2.51 * col + 0.03)) / (col * (2.43 * col + 0.59) + 0.14));
					col += (hashI(int2(px), 0xABCDu) - 0.5) / 255.0;

					return float4(col, 1.0f);
				}
			)";
}

struct positions_buffer_return {
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> SRV;
};

positions_buffer_return create_positions_buffer(const std::vector<unsigned int>& positions, ComPtr<ID3D11Device> device) {
    ComPtr<ID3D11Buffer> buffer;
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = static_cast<unsigned int>(positions.size() * sizeof(unsigned int));
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = sizeof(DirectX::XMUINT3);

    D3D11_SUBRESOURCE_DATA data = {};
    data.pSysMem = positions.data();

    device->CreateBuffer(&desc, &data, &buffer);

    ComPtr<ID3D11ShaderResourceView> SRV;
    D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
    srv_desc.Format = DXGI_FORMAT_UNKNOWN;
    srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    srv_desc.Buffer.FirstElement = 0;
    srv_desc.Buffer.NumElements = static_cast<unsigned int>(positions.size() / 3);

    device->CreateShaderResourceView(buffer.Get(), &srv_desc, &SRV);

    return { buffer, SRV };
}

std::vector<unsigned int> compress_positions_xyz(const std::vector<float>& vertices) {
    constexpr std::size_t floats_per_vertex = 7;
    constexpr std::size_t uints_per_triangle = 3;   // [half2 min xy] [half2 max xy] [float min z]
    const std::size_t num_triangles = vertices.size() / (floats_per_vertex * 3);

    std::vector<unsigned int> result(num_triangles * uints_per_triangle);

    for (std::size_t t = 0; t < num_triangles; t++) {
        unsigned int* out = result.data() + t * uints_per_triangle;
        const float* v0 = vertices.data() + t * 3 * floats_per_vertex;

        float minx = v0[0], maxx = v0[0];
        float miny = v0[1], maxy = v0[1];
        float minz = v0[2];

        for (std::size_t v = 1; v < 3; v++) {
            const float* vert = v0 + v * floats_per_vertex;
            minx = min(minx, vert[0]);
            maxx = max(maxx, vert[0]);
            miny = min(miny, vert[1]);
            maxy = max(maxy, vert[1]);
            minz = min(minz, vert[2]);
        }

        out[0] = pack_float2_to_half2(minx, miny);
        out[1] = pack_float2_to_half2(maxx, maxy);
        out[2] = std::bit_cast<std::uint32_t>(minz);
    }
    return result;
}

struct positions_xyz_buffer_return {
    ComPtr<ID3D11Buffer> buffer;
    ComPtr<ID3D11ShaderResourceView> SRV;
};

positions_xyz_buffer_return create_positions_xyz_buffer(const std::vector<unsigned int>& data_in, ComPtr<ID3D11Device> device) {
    constexpr unsigned int uints_per_triangle = 5;
    constexpr unsigned int stride = uints_per_triangle * sizeof(unsigned int); // 24 bytes = uint3x2
    const unsigned int num_elements = static_cast<unsigned int>(data_in.size() / uints_per_triangle);

    ComPtr<ID3D11Buffer> buffer;
    D3D11_BUFFER_DESC desc = {};
    desc.ByteWidth = static_cast<unsigned int>(data_in.size() * sizeof(unsigned int));
    desc.Usage = D3D11_USAGE_DEFAULT;
    desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
    desc.CPUAccessFlags = 0;
    desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
    desc.StructureByteStride = stride;

    D3D11_SUBRESOURCE_DATA data = {};
    data.pSysMem = data_in.data();

    HRESULT hr = device->CreateBuffer(&desc, &data, &buffer);
    if (FAILED(hr)) {
        std::cout << "create_positions_xyz_buffer: CreateBuffer failed (0x" << std::hex << hr << std::dec << ")\n";
        return {};
    }

    ComPtr<ID3D11ShaderResourceView> SRV;
    D3D11_SHADER_RESOURCE_VIEW_DESC srv_desc = {};
    srv_desc.Format = DXGI_FORMAT_UNKNOWN;
    srv_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
    srv_desc.Buffer.FirstElement = 0;
    srv_desc.Buffer.NumElements = num_elements;

    hr = device->CreateShaderResourceView(buffer.Get(), &srv_desc, &SRV);
    if (FAILED(hr)) {
        std::cout << "create_positions_xyz_buffer: CreateShaderResourceView failed (0x" << std::hex << hr << std::dec << ")\n";
        return {};
    }
    return { buffer, SRV };
}
