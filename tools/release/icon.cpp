// Offline Silic2 app icon. A stepped orbit around the slit from the title screen.
// Generate the individual PNG representations directly, including small Retina
// sizes. Requires only the system zlib. No fonts, raster input or network.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <vector>
#include <zlib.h>

namespace {
using Bytes = std::vector<unsigned char>;
struct RGB { double r, g, b; };
RGB mix(RGB a, RGB b, double t) {
    const double w = std::clamp(t, 0., 1.);
    return {a.r+(b.r-a.r)*w, a.g+(b.g-a.g)*w, a.b+(b.b-a.b)*w};
}

RGB emblem(double u, double v, int n) {
    const double scale = std::min(n, 128) / 2.;
    const double x = (std::floor(u * scale) + .5) / scale;
    const double y = (std::floor(v * scale) + .5) / scale;
    const double ax = std::abs(x), ay = std::abs(y), r = std::hypot(x, y);
    const double angle = std::atan2(y, x);
    const double rays = std::sin(47*angle + 8*r)*.45 + std::cos(21*angle - r*4)*.55;
    const RGB bone{255,243,212}, deep{2,5,14}, ice{138,220,255}, blue{34,97,183};
    RGB c = mix({5,8,18}, {28,46,62}, .35 - v*.52);
    const double lid = .435 - .79 * std::pow(ax, 1.65);
    const double d = ay - lid;
    c = mix(c, blue, .42 * std::exp(-std::abs(d)*9.));
    if (d < .015) c = mix(deep, blue, .50 - y*.55 + .15*rays);
    if (r < .405) c = mix({9,20,56}, ice, .42 + .26*rays + (.30-r)*2.3);
    if (r < .29) c = mix(blue, ice, .85 + rays*.24);
    if (r < .24) c = deep;
    if (d > -.025 && d < .052 && ax < .74) c = mix(ice, bone, .50 - y*1.5);
    if (n >= 64 && d > .09 && d < .108 && ax < .48) c = mix(c, ice, .6);
    if (ax * 2.35 + ay < .345) c = y > 0 ? blue : ice;
    if (ax * 3.4 + ay < .265) c = bone;
    if (ay > .56 && ay < .71 && ax < (.71-ay)*.56) c = {249,184,103};
    return c;
}

void word(Bytes &buffer, uint32_t x) {
    for (int shift : {24,16,8,0}) buffer.push_back((x >> shift) & 255);
}
void chunk(Bytes &out, const char* id, const Bytes &data, bool png) {
    if (png) word(out, data.size());
    const size_t start = out.size();
    out.insert(out.end(), id, id+4);
    if (!png) word(out, data.size()+8);
    out.insert(out.end(), data.begin(), data.end());
    if (png) word(out, crc32(0, out.data()+start, out.size()-start));
}
Bytes draw(int n) {
    Bytes raw, header;
    for (int j=0; j<n; ++j) {
        raw.push_back(0);
        for (int i=0; i<n; ++i) {
            const double u = (2.*i+1)/n-1, v = (2.*j+1)/n-1;
            const double radius = .87 - std::pow(std::pow(u,6.)+std::pow(v,6.), 1./6.);
            RGB c = emblem(u, v, n);
            if (radius < .012) c = mix(c, {127,154,177}, .4 - .3*v);
            for (double value : {c.r, c.g, c.b, std::clamp(radius*n*.5+.5, 0., 1.)*255.})
                raw.push_back(static_cast<unsigned char>(std::round(value)));
        }
    }
    word(header,n); word(header,n);
    header.insert(header.end(), {8,6,0,0,0});
    uLongf size = compressBound(raw.size());
    Bytes data(size);
    if (compress2(data.data(), &size, raw.data(), raw.size(), 9) != Z_OK)
        throw std::runtime_error("icon compression failed");
    data.resize(size);
    Bytes png{137,80,78,71,13,10,26,10};
    chunk(png,"IHDR",header,true); chunk(png,"IDAT",data,true); chunk(png,"IEND",{},true);
    return png;
}
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const struct {const char* type; int size;} images[] = {
        {"icp4",16}, {"icp5",32}, {"icp6",64}, {"ic07",128}, {"ic08",256},
        {"ic09",512}, {"ic10",1024}, {"ic11",32}, {"ic12",64}, {"ic13",256}, {"ic14",512}
    };
    Bytes icons, file;
    for (const auto &image : images) chunk(icons, image.type, draw(image.size), false);
    chunk(file, "icns", icons, false);
    std::ofstream output(argv[1], std::ios::binary);
    output.write(reinterpret_cast<const char*>(file.data()), file.size());
    output.close();
    return output ? 0 : 1;
}
