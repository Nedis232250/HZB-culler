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
				hzb_culler->reset_HZB_shaders(width, height);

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
		case WM_SYSCOMMAND: {
			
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
			std::cout << "\nOcclusion status set to ON.\n";
			occlusion = true;
			break;
		}
		else if (answer == "N" || answer == "n") {
			std::cout << "\nOcclusion status set to OFF.\n";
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
			ps_src = return_nebula();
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

	std::vector<float> uncompressed_positions = read_f32_file("hello.bin", num_triangles, threads_used);
	std::vector<unsigned int> compressed_vertices = compress_vertices(uncompressed_positions);
	std::vector<unsigned int> positions = compress_positions(uncompressed_positions);
	std::vector<unsigned int> positions3d = compress_positions_xyz(uncompressed_positions);

	hzb_culler.emplace(device, ctx, debug, num_triangles);

	ComPtr<ID3D11Buffer> vertex_buffer;
	D3D11_BUFFER_DESC vertex_buffer_desc = {};
	vertex_buffer_desc.ByteWidth = static_cast<unsigned int>(sizeof(float)) * (compressed_vertices.size());
	vertex_buffer_desc.Usage = D3D11_USAGE_DEFAULT;
	vertex_buffer_desc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
	vertex_buffer_desc.CPUAccessFlags = 0;
	vertex_buffer_desc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	vertex_buffer_desc.StructureByteStride = static_cast<unsigned int>(sizeof(float));
	
	D3D11_SUBRESOURCE_DATA vertex_buffer_data = {};
	vertex_buffer_data.pSysMem = compressed_vertices.data();

	device->CreateBuffer(&vertex_buffer_desc, &vertex_buffer_data, &vertex_buffer);
	
	ComPtr<ID3D11ShaderResourceView> vertex_buffer_SRV;
	D3D11_SHADER_RESOURCE_VIEW_DESC vertex_buffer_SRV_desc = {};
	vertex_buffer_SRV_desc.Format = DXGI_FORMAT_UNKNOWN;
	vertex_buffer_SRV_desc.Buffer.FirstElement = 0;
	vertex_buffer_SRV_desc.Buffer.ElementWidth = static_cast<unsigned int>(sizeof(float));
	vertex_buffer_SRV_desc.Buffer.NumElements = compressed_vertices.size();
	vertex_buffer_SRV_desc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;

	device->CreateShaderResourceView(vertex_buffer.Get(), &vertex_buffer_SRV_desc, &vertex_buffer_SRV);

	positions_buffer_return positions_buffer = create_positions_buffer(positions, device);
	positions_xyz_buffer_return positions_buffer_xyz = create_positions_xyz_buffer(positions3d, device);

	hzb_culler->create_HZB_mips(width, height);
	hzb_culler->create_HZB_shaders(width, height);

	ComPtr<ID3D11PixelShader> ps;
	ComPtr<ID3DBlob> shader_blob = compile_shader(ps_src, "ps_5_0", "Pixel Shader");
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
	rs_desc.CullMode = D3D11_CULL_NONE;
	rs_desc.FrontCounterClockwise = false;

	ComPtr<ID3D11RasterizerState> rs;
	device->CreateRasterizerState(&rs_desc, &rs);
	ctx->RSSetState(rs.Get());

	D3D11_DEPTH_STENCIL_DESC ds_desc = {};
	ds_desc.DepthEnable = TRUE;
	ds_desc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	ds_desc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;

	ComPtr<ID3D11DepthStencilState> ds;
	device->CreateDepthStencilState(&ds_desc, &ds);
	ctx->OMSetDepthStencilState(ds.Get(), 0);

	GPUTimer cull_timer(device.Get());
	FPSCounter fps_counter{};
	MSG msg = {};
	float clear_color[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

	created = true;
	if (occlusion) {
		while (running) {
			high_resolution_clock start = std::chrono::high_resolution_clock::now();
			send_message(msg);

			hzb_culler->select_occluders(num_triangles, positions_buffer.SRV);

			ctx->ClearRenderTargetView(RTV.Get(), clear_color);
			ctx->ClearDepthStencilView(DSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

			cull_timer.begin(ctx.Get());
			hzb_culler->copy_results_to_RENDERPIPELINE();
			hzb_culler->rasterize_occluders(vertex_buffer_SRV, DSV_return_resize);
			hzb_culler->downsample_depth_buffer(DSV_return_resize, width, height);
			ComPtr<ID3D11ShaderResourceView> status_buffer_SRV = hzb_culler->cull(positions_buffer_xyz.SRV, num_triangles);
			std::vector<ID3D11ShaderResourceView*> render_SRVs = { vertex_buffer_SRV.Get(), status_buffer_SRV.Get() };
			cull_timer.end(ctx.Get());

			hzb_culler->copy_results_to_RENDERPIPELINE();
			hzb_culler->set_default_vs();
			ctx->VSSetShaderResources(0, static_cast<unsigned int>(render_SRVs.size()), render_SRVs.data());
			ctx->PSSetShader(ps.Get(), nullptr, 0);
			ctx->OMSetRenderTargets(1, RTV.GetAddressOf(), DSV.Get());
			hzb_culler->draw_indirect();
			swapchain->Present(0, DXGI_PRESENT_ALLOW_TEARING);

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

			hzb_culler->set_nocc();
			ctx->VSSetShaderResources(0, 1, vertex_buffer_SRV.GetAddressOf());
			ctx->PSSetShader(ps.Get(), nullptr, 0);
			ctx->PSSetShaderResources(0, 0, nullptr);
			ctx->ClearRenderTargetView(RTV.Get(), clear_color);
			ctx->ClearDepthStencilView(DSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
			ctx->OMSetRenderTargets(1, RTV.GetAddressOf(), DSV.Get());
			ctx->Draw(num_triangles * 3, 0);
			swapchain->Present(0, DXGI_PRESENT_ALLOW_TEARING);

			high_resolution_clock end = std::chrono::high_resolution_clock::now();

			FPSReturn fps = fps_counter.check_fps();
			if (fps.second) SetWindowTextA(window, std::to_string(std::chrono::duration<double, std::milli>(end - start).count()).c_str());
		}
	}

	return 0;
}
