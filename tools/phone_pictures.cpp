// makes smaller copies of the 3D pictures for the phone: phone_pictures <windows/data3d> <android/data3d>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#define STB_IMAGE_RESIZE_IMPLEMENTATION
#include "stb_image_resize2.h"
#include <filesystem>
#include <string>
#include <vector>
#include <thread>
#include <atomic>
namespace fs = std::filesystem;
int main(int, char** v) {
    std::vector<fs::path> f; for (auto& e : fs::directory_iterator(v[1])) f.push_back(e.path()); stbi_write_png_compression_level = 9; std::atomic<size_t> k{ 0 }; std::vector<std::thread> th;
    for (int t = 0; t < 6; t++) th.emplace_back([&] { for (size_t i; (i = k++) < f.size();) { std::string n = f[i].filename().string(), o = std::string(v[2]) + "/" + n; bool png = n.size() > 4 && n.substr(n.size() - 4) == ".png", jpg = n.size() > 4 && n.substr(n.size() - 4) == ".jpg";
        auto has = [&](const char* s) { return n.find(s) != std::string::npos; }; int w = 0, h = 0, c = 0; if ((png || jpg) && !stbi_info(f[i].string().c_str(), &w, &h, &c)) return; int W = w, H = h;
        if (png || jpg) { if (has("street1.jpg") || has("street1_bg") || has("street1_sky")) { W = 4096; H = 2540; } else if (has("fx_fire")) { W = w / 2; H = h / 2; } else if (has("fx_") || has("marks") || has("shadow") || has("opacity.png")) {} else if (n == "soldier.jpg") {} else if (has("_head_n") || has("soldier_n") || has("f22")) W = H = 1024; else if (has("_n.png")) { W = w / 2; H = h / 2; } else if (w > 1024) W = H = 1024; }
        if (W == w && H == h) { fs::copy_file(f[i], o, fs::copy_options::overwrite_existing); continue; }
        if (has("street1_sky")) c = 1; unsigned char* p = stbi_load(f[i].string().c_str(), &w, &h, nullptr, c); if (!p) { printf("cannot read %s\n", n.c_str()); continue; } std::vector<unsigned char> q((size_t)W * H * c);
        stbir_resize_uint8_linear(p, w, h, 0, q.data(), W, H, 0, c == 4 ? STBIR_4CHANNEL : (stbir_pixel_layout)c); if (jpg) stbi_write_jpg(o.c_str(), W, H, c, q.data(), 90); else stbi_write_png(o.c_str(), W, H, c, q.data(), 0); stbi_image_free(p); } });
    for (auto& t : th) t.join(); return 0;
}
