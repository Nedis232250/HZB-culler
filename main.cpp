#include <iostream>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_3.h>
#include <d3d11_1.h>
#include <wrl/client.h>
#include <chrono>
#include <algorithm>
#include "utils.hpp"
#include "HZBCuller.hpp"
#pragma comment(linker, "/SUBSYSTEM:WINDOWS")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d3dcompiler.lib")

const static LPCWSTR lp_class_name = L"window_class";
static bool running = true;
HWND window;
unsigned int width = 1920;
unsigned int height = 1080;
using namespace Microsoft::WRL;
bool created = false;
ID3D11UnorderedAccessView* null_uav = nullptr;
ID3D11ShaderResourceView* null_srv = nullptr;

ComPtr<IDXGISwapChain> swapchain;
ComPtr<ID3D11RenderTargetView> RTV;
ComPtr<ID3D11Texture2D> DSV_tex;
ComPtr<ID3D11DepthStencilView> DSV;
ComPtr<IDXGIFactory> factory;
ComPtr<ID3D11Device> device;
ComPtr<ID3D11DeviceContext> ctx;
HZBCuller hzb_culler;
DSV_return DSV_return_resize;

LRESULT w_proc(HWND wnd, UINT msg, WPARAM wparam, LPARAM lparam) {
	switch (msg) {
	case WM_QUIT:
	case WM_DESTROY: {
		PostQuitMessage(0);
		running = false;
		break;
	}
	case WM_EXITSIZEMOVE: {
		if (created) {
			std::vector<unsigned int> dimensions;
			dimensions = client_dimensions(window);
			width = std::clamp(dimensions.at(0), 0u, 1920u);
			height = std::clamp(dimensions.at(1), 0u, 1080u);

			if (swapchain) swapchain.Reset();
			if (RTV) RTV.Reset();

			ctx->OMSetRenderTargets(0, nullptr, nullptr);
			RTV.Reset();
			swapchain.Reset();
			ctx->Flush();

			swapchain_return swapchain_rtv = create_swapchain(width, height, window, factory, device);
			swapchain = swapchain_rtv.swpachain;
			RTV = swapchain_rtv.RTV;

			if (DSV) DSV.Reset();
			if (DSV_tex) DSV_tex.Reset();

			DSV_return_resize = create_DSV(width, height, device);
			DSV_tex = DSV_return_resize.DSV_tex;
			DSV = DSV_return_resize.DSV;

			std::cout << "width " << width << " height " << height << "\n";

			hzb_culler->reset_HZB_mips(width, height);

			D3D11_VIEWPORT viewport = {};
			viewport.TopLeftX = 0.0f;
			viewport.TopLeftY = 0.0f;
			viewport.Width = static_cast<float>(width);
			viewport.Height = static_cast<float>(height);
			viewport.MinDepth = 0.0f;
			viewport.MaxDepth = 1.0f;
			ctx->RSSetViewports(1, &viewport);

			hzb_culler->create_reset_dimensions_buffer(width, height);
		}

		break;
	}
	}

	return DefWindowProcW(wnd, msg, wparam, lparam);
}

int WinMain([[maybe_unused]] HINSTANCE h_instance, [[maybe_unused]] HINSTANCE p_instance, [[maybe_unused]] LPSTR lp_cmdln, int n_cmd_show) {
	std::string ps_src;
	SetProcessDPIAware();
	attach_console();

	bool debug{}, occlusion{};
	unsigned short threads_used = static_cast<unsigned short>(find_cores());

	std::string answer;

	while (true) {
		std::cout << "Set occlusion status (Y/y for yes, N/n for no):\n";
		std::cin >> answer;

		if (answer == "Y" || answer == "y") {
			std::cout << "\nOcclusion status set to debug.\n";
			occlusion = true;
			break;
		}
		else if (answer == "N" || answer == "n") {
			std::cout << "\nOcclusion status set to not debug.\n";
			occlusion = false;
			break;
		}
		else {
			std::cout << "\nInvalid answer.\n";
		}
	}

	std::cout << "\n";

	while (true) {
		std::cout << "Set multithreading count (D/d for default):\n";
		std::cin >> answer;

		if (answer == "D" || answer == "d") {
			std::cout << "\nMultithreading status set to default: " << threads_used << " cores.\n";
			break;
		}
		else if (std::isdigit(answer.at(0))) {
			std::cout << "\nMultithreading status set to " << answer.at(0) << " cores.\n";
			threads_used = static_cast<unsigned short>(std::isdigit(answer.at(0)));
			break;
		}
		else {
			std::cout << "\nInvalid answer.\n";
		}
	}

	std::cout << "\n";

	while (true) {
		std::cout << "Set debug status (Y/y for yes, N/n for no):\n";
		std::cin >> answer;

		if (answer == "Y" || answer == "y") {
			std::cout << "\nDebug status set to debug.\n";
			debug = true;
			break;
		}
		else if (answer == "N" || answer == "n") {
			std::cout << "\nDebug status set to not debug.\n";
			debug = false;
			break;
		}
		else {
			std::cout << "\nInvalid answer.\n";
		}
	}

	std::cout << "\n";

	unsigned int num_triangles = 1;
	while (true) {
		std::cout << "Set num_triangles (D/d for default, 5,000,000, PS/ps/Ps/pS, 1,250,000, a # for custom):\n";
		std::cin >> answer;

		if (answer == "D" || answer == "d") {
			std::cout << "\nnum_triangles set to 5,000,000.\n";
			num_triangles = 5000000;
			break;
		}
		else if (answer == "PS" || answer == "Ps" || answer == "pS" || answer == "ps") {
			std::cout << "\nnum_triangles set to 1,250,000\n";
			num_triangles = 1250000;
			break;
		}
		else if (is_int(answer)) {
			std::cout << "\nnum_triangles set to " << answer << "\n";
			num_triangles = std::stoi(answer);
			break;
		}
		else {
			std::cout << "\nInvalid answer.\n";
		}
	}

	while (true) {
		std::cout << "Nebula blur? (Y/y for yes, N/n for no):\n";
		std::cin >> answer;

		if (answer == "Y" || answer == "y") {
			// AI Generated for occlusion culling proof of concept in Pixel Shader intensive tasks
			ps_src = R"(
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
			break;
		}
		else if (answer == "N" || answer == "n") {
			ps_src = R"(
				struct VSOutput {
					float4 position : SV_Position;
					uint   color    : TEXCOORD0;
				};

				float4 unpackARGB(uint packed) {
					float4 color;
					color.b = float( packed        & 0xFF);
					color.g = float((packed >> 8)  & 0xFF);
					color.r = float((packed >> 16) & 0xFF);
					color.a = float((packed >> 24) & 0xFF);
					return color / 255.0f;
				}

				float4 main(VSOutput input) : SV_TARGET {
					return float4(unpackARGB(input.color));
				}
			)";
			debug = false;
			break;
		}
		else {
			std::cout << "\nInvalid answer.\n";
		}
	}

	std::cout << "\n";

	unsigned int flags0_device_creation = 0;
	unsigned int flags0_factory_creation = 0;
	if (debug) {
		flags0_device_creation = D3D11_CREATE_DEVICE_DEBUG;
		flags0_factory_creation = DXGI_CREATE_FACTORY_DEBUG;
	}

	D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags0_device_creation, nullptr, 0, D3D11_SDK_VERSION, &device, nullptr, &ctx);
	CreateDXGIFactory2(flags0_factory_creation, IID_PPV_ARGS(&factory));
	create_wndclass(lp_class_name, w_proc);
	window = CreateWindowExW(0, lp_class_name, L"HI-Z occlusion culler", WS_OVERLAPPEDWINDOW, 0, 0, width, height, 0, 0, 0, 0);
	ShowWindow(window, n_cmd_show);

	std::vector<unsigned int> compressed_vertices = compress_vertices(read_f32_file("hello.bin", num_triangles, threads_used));
	std::cout << "triangles loaded: " << compressed_vertices.size() / 9 << "\n";

	hzb_culler.emplace(device, ctx, debug, num_triangles);

	D3D11_SUBRESOURCE_DATA vertex_buffer_data = {};
	vertex_buffer_data.pSysMem = compressed_vertices.data();

	ComPtr<ID3D11Buffer> vertex_buffer;
	D3D11_BUFFER_DESC vertex_buffer_desc = {};
	vertex_buffer_desc.ByteWidth = static_cast<unsigned int>(sizeof(float)) * (compressed_vertices.size());
	vertex_buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vertex_buffer_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
	vertex_buffer_desc.CPUAccessFlags = 0;
	vertex_buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	vertex_buffer_desc.StructureByteStride = static_cast<unsigned int>(sizeof(float));

	//device->CreateBuffer(&vertex_buffer_desc, &vertex_buffer_data, &vertex_buffer);
	device->CreateBuffer(&vertex_buffer_desc, nullptr, &vertex_buffer);

	ComPtr<ID3D11Buffer> vertex_staging_buffer;
	D3D11_BUFFER_DESC vertex_staging_desc = vertex_buffer_desc;
	vertex_staging_desc.Usage = D3D11_USAGE_DYNAMIC;
	vertex_staging_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	vertex_staging_desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	//device->CreateBuffer(&vertex_staging_desc, nullptr, &vertex_staging_buffer);
	device->CreateBuffer(&vertex_staging_desc, &vertex_buffer_data, &vertex_staging_buffer);

	ComPtr<ID3D11ShaderResourceView> vertex_buffer_SRV;
	D3D11_SHADER_RESOURCE_VIEW_DESC vertex_buffer_SRV_desc = {};
	vertex_buffer_SRV_desc.Format = DXGI_FORMAT_UNKNOWN;
	vertex_buffer_SRV_desc.Buffer.FirstElement = 0;
	vertex_buffer_SRV_desc.Buffer.ElementWidth = static_cast<unsigned int>(sizeof(float));
	vertex_buffer_SRV_desc.Buffer.NumElements = compressed_vertices.size();
	vertex_buffer_SRV_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;

	device->CreateShaderResourceView(vertex_buffer.Get(), &vertex_buffer_SRV_desc, &vertex_buffer_SRV);

	ComPtr<ID3D11ShaderResourceView> vertex_staging_SRV;
	device->CreateShaderResourceView(vertex_staging_buffer.Get(), &vertex_buffer_SRV_desc, &vertex_staging_SRV);

	ComPtr<ID3D11UnorderedAccessView> vertex_buffer_UAV;
	D3D11_UNORDERED_ACCESS_VIEW_DESC vertex_buffer_UAV_desc = {};
	vertex_buffer_UAV_desc.Buffer.FirstElement = 0;
	vertex_buffer_UAV_desc.Buffer.Flags = 0;
	vertex_buffer_UAV_desc.Buffer.NumElements = compressed_vertices.size();
	vertex_buffer_UAV_desc.Format = DXGI_FORMAT_UNKNOWN;
	vertex_buffer_UAV_desc.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;

	device->CreateUnorderedAccessView(vertex_buffer.Get(), &vertex_buffer_UAV_desc, &vertex_buffer_UAV);

	hzb_culler->create_HZB_mips(width, height);
	hzb_culler->create_HZB_shaders(width, height);

	ComPtr<ID3D11PixelShader> ps;
	ComPtr<ID3DBlob> shader_blob;
	ComPtr<ID3DBlob> error_blob;
	HRESULT hr;

	hr = D3DCompile(ps_src.c_str(), strlen(ps_src.c_str()), nullptr, nullptr, nullptr, "main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &shader_blob, &error_blob);
	if (FAILED(hr)) {
		if (error_blob.Get()->GetBufferSize() > 0) {
			OutputDebugStringA((const char*)error_blob.Get()->GetBufferPointer());
		}
	}

	device->CreatePixelShader(shader_blob.Get()->GetBufferPointer(), shader_blob.Get()->GetBufferSize(), nullptr, &ps);

	KILLCOMPTRREF
		DSV_return DSV_return_ = create_DSV(width, height, device);
	DSV_tex = DSV_return_.DSV_tex;
	DSV = DSV_return_.DSV;

	swapchain_return swapchain_rtv = create_swapchain(width, height, window, factory, device);
	swapchain = swapchain_rtv.swpachain;
	RTV = swapchain_rtv.RTV;
	EXITKILL

		DSV_return_resize = { DSV_tex, DSV };
	hzb_culler->create_reset_dimensions_buffer(width, height);

	FPSCounter fps_counter{};

	float clear_color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	created = true;

	MSG msg = {};

	D3D11_VIEWPORT viewport = {};
	viewport.TopLeftX = 0.0f;
	viewport.TopLeftY = 0.0f;
	viewport.Width = static_cast<float>(width);
	viewport.Height = static_cast<float>(height);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;

	ctx->RSSetViewports(1, &viewport);
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	D3D11_RASTERIZER_DESC rs_desc = {};
	rs_desc.FillMode = D3D11_FILL_SOLID;
	rs_desc.CullMode = D3D11_CULL_NONE;  // disable to test
	rs_desc.FrontCounterClockwise = false;

	ComPtr<ID3D11RasterizerState> rs;
	device->CreateRasterizerState(&rs_desc, &rs);

	ctx->RSSetState(rs.Get());

	unsigned int num_vertices = static_cast<unsigned int>(num_triangles * 3);
	unsigned int dispatchX = (static_cast<unsigned int>(num_triangles) + 127) / 128;

	UINT total_groups = (num_vertices + 255) / 256;
	UINT groups_x = min(total_groups, 65535u);
	UINT groups_y = (total_groups + groups_x - 1) / groups_x;

	CullGpuTimer cull_timer;
	cull_timer.init(device.Get());

	// The compute shader takes vertex_staging_SRV -> vertex_buffer_UAV

	D3D11_DEPTH_STENCIL_DESC ds_desc = {};
	ds_desc.DepthEnable = TRUE;
	ds_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	ds_desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

	ComPtr<ID3D11DepthStencilState> ds;
	device->CreateDepthStencilState(&ds_desc, &ds);
	ctx->OMSetDepthStencilState(ds.Get(), 0);

	ctx->CopyResource(vertex_buffer.Get(), vertex_staging_buffer.Get());
	if (occlusion) {
		while (running) {
			high_resolution_clock start = std::chrono::high_resolution_clock::now();
			send_message(msg);
			unsigned int num_mips = static_cast<unsigned int>(ceil(log2(static_cast<float>(min(width, height)))));

			//
			cull_timer.begin(ctx.Get());
			std::vector<ID3D11ShaderResourceView*> render_SRVs = hzb_culler->cull(vertex_buffer_SRV, dispatchX, ps, clear_color, width, height, DSV_return_resize, RTV, cull_timer);
			cull_timer.end(ctx.Get());
			//
			ctx->VSSetShaderResources(0, static_cast<unsigned int>(render_SRVs.size()), render_SRVs.data());
			ctx->PSSetShader(ps.Get(), nullptr, 0);
			ctx->OMSetRenderTargets(1, RTV.GetAddressOf(), DSV.Get());

			hzb_culler->draw_indirect();

			swapchain->Present(0, 0);

			high_resolution_clock end = std::chrono::high_resolution_clock::now();

			FPSReturn fps = fps_counter.check_fps();
			if (fps.second) {
				double cpu_ms = std::chrono::duration<double, std::milli>(end - start).count();
				std::string title = "Total: " + std::to_string(cpu_ms) +
					" ms | GPU cull: " + std::to_string(cull_timer.cull_ms) + " ms";
				SetWindowTextA(window, title.c_str());
			}
		}
	}
	else {
		while (running) {
			high_resolution_clock start = std::chrono::high_resolution_clock::now();
			send_message(msg);

			hzb_culler->set_default_vs();
			ctx->VSSetShaderResources(0, 1, vertex_buffer_SRV.GetAddressOf());
			ctx->PSSetShader(ps.Get(), nullptr, 0);
			ctx->PSSetShaderResources(0, 0, nullptr);
			ctx->ClearRenderTargetView(RTV.Get(), clear_color);
			ctx->ClearDepthStencilView(DSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
			ctx->OMSetRenderTargets(1, RTV.GetAddressOf(), DSV.Get());
			ctx->Draw(num_triangles * 3, 0);

			swapchain->Present(0, 0);

			high_resolution_clock end = std::chrono::high_resolution_clock::now();

			FPSReturn fps = fps_counter.check_fps();
			if (fps.second) SetWindowTextA(window, std::to_string(std::chrono::duration<double, std::milli>(end - start).count()).c_str());
		}
	}

	return 0;
}
