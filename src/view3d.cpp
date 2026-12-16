// ms74ro.View3D - Total Commander Lister plugin: STL + 3MF viewer (OpenGL 1.x, no external dependencies)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#include <vector>
#include <string>
#include <map>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <cstdarg>
#include <algorithm>

static HINSTANCE g_inst;
BOOL APIENTRY DllMain(HMODULE h, DWORD r, LPVOID) {
    if (r == DLL_PROCESS_ATTACH) { g_inst = h; DisableThreadLibraryCalls(h); }
    return TRUE;
}

// ------------------------------------------------------------------ model
static const float kDefR = 0.62f, kDefG = 0.73f, kDefB = 0.88f;   // default surface color
struct Model {
    std::vector<float> pos, nrm, nrmFlat, col;   // 9 floats per triangle (3 vertices); nrm = smooth, nrmFlat = per face; col = rgb per vertex (empty: no colors)
    float bmin[3] = {0, 0, 0}, bmax[3] = {0, 0, 0};
    std::string kind;
    bool hasColor = false;
    size_t tris() const { return pos.size() / 9; }
};

// Per-vertex normals: vertices at the same position share a normal averaged over the faces within the crease angle.
static void Smooth(Model& m) {
    size_t n = m.tris(), nv = n * 3;
    m.nrm = m.nrmFlat;
    if (n == 0) return;
    double dx = m.bmax[0] - m.bmin[0], dy = m.bmax[1] - m.bmin[1], dz = m.bmax[2] - m.bmin[2];
    double eps = std::max(std::sqrt(dx * dx + dy * dy + dz * dz) * 1e-5, 1e-12);
    struct K { int32_t x, y, z; uint32_t i; };
    std::vector<K> ks(nv);
    for (size_t i = 0; i < nv; i++) {
        const float* p = &m.pos[i * 3];
        ks[i] = {(int32_t)std::floor((p[0] - m.bmin[0]) / eps + 0.5), (int32_t)std::floor((p[1] - m.bmin[1]) / eps + 0.5),
                 (int32_t)std::floor((p[2] - m.bmin[2]) / eps + 0.5), (uint32_t)i};
    }
    std::sort(ks.begin(), ks.end(), [](const K& a, const K& b) {
        if (a.x != b.x) return a.x < b.x;
        if (a.y != b.y) return a.y < b.y;
        return a.z < b.z;
    });
    std::vector<float> w(n);
    for (size_t t = 0; t < n; t++) {
        const float* p = &m.pos[t * 9];
        float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]}, e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
        float c0 = e1[1] * e2[2] - e1[2] * e2[1], c1 = e1[2] * e2[0] - e1[0] * e2[2], c2 = e1[0] * e2[1] - e1[1] * e2[0];
        w[t] = std::sqrt(c0 * c0 + c1 * c1 + c2 * c2);
    }
    const float kCos = 0.766f;     // 40 degrees
    for (size_t a = 0; a < nv;) {
        size_t b = a + 1;
        while (b < nv && ks[b].x == ks[a].x && ks[b].y == ks[a].y && ks[b].z == ks[a].z) b++;
        if (b - a > 1 && b - a <= 64) {
            for (size_t u = a; u < b; u++) {
                const float* fu = &m.nrmFlat[(size_t)ks[u].i / 3 * 9];     // face normal (same for the 3 corners)
                float s0 = 0, s1 = 0, s2 = 0;
                for (size_t q = a; q < b; q++) {
                    size_t tq = ks[q].i / 3;
                    const float* fq = &m.nrmFlat[tq * 9];
                    if (fu[0] * fq[0] + fu[1] * fq[1] + fu[2] * fq[2] >= kCos) { s0 += fq[0] * w[tq]; s1 += fq[1] * w[tq]; s2 += fq[2] * w[tq]; }
                }
                float l = std::sqrt(s0 * s0 + s1 * s1 + s2 * s2);
                if (l > 0) { float* o = &m.nrm[(size_t)ks[u].i * 3]; o[0] = s0 / l; o[1] = s1 / l; o[2] = s2 / l; }
            }
        }
        a = b;
    }
}

static void Finish(Model& m) {
    size_t n = m.tris();
    m.nrmFlat.assign(m.pos.size(), 0.f);
    float mn[3] = {1e30f, 1e30f, 1e30f}, mx[3] = {-1e30f, -1e30f, -1e30f};
    for (size_t i = 0; i < n; i++) {
        const float* p = &m.pos[i * 9];
        float e1[3] = {p[3] - p[0], p[4] - p[1], p[5] - p[2]};
        float e2[3] = {p[6] - p[0], p[7] - p[1], p[8] - p[2]};
        float c[3] = {e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]};
        float l = std::sqrt(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
        if (l > 0) { c[0] /= l; c[1] /= l; c[2] /= l; } else { c[0] = 0; c[1] = 0; c[2] = 1; }
        for (int v = 0; v < 3; v++)
            for (int k = 0; k < 3; k++) {
                m.nrmFlat[i * 9 + v * 3 + k] = c[k];
                float x = p[v * 3 + k];
                if (x < mn[k]) mn[k] = x;
                if (x > mx[k]) mx[k] = x;
            }
    }
    if (n == 0) { for (int k = 0; k < 3; k++) mn[k] = mx[k] = 0; }
    for (int k = 0; k < 3; k++) { m.bmin[k] = mn[k]; m.bmax[k] = mx[k]; }
    if (m.col.size() != m.pos.size()) m.col.clear();
    Smooth(m);
}

static bool LoadAll(const wchar_t* path, std::vector<uint8_t>& d) {
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, 0);
    if (h == INVALID_HANDLE_VALUE) return false;
    LARGE_INTEGER sz;
    if (!GetFileSizeEx(h, &sz) || sz.QuadPart > 1500000000LL) { CloseHandle(h); return false; }
    d.resize((size_t)sz.QuadPart);
    size_t done = 0;
    while (done < d.size()) {
        DWORD n = 0, want = (DWORD)std::min<size_t>(d.size() - done, 1 << 24);
        if (!::ReadFile(h, &d[done], want, &n, 0) || n == 0) break;
        done += n;
    }
    CloseHandle(h);
    d.resize(done);
    return true;
}

// ------------------------------------------------------------------ STL
static bool ParseSTL(const std::vector<uint8_t>& d, Model& m) {
    size_t sz = d.size();
    bool bin = false;
    uint32_t n = 0;
    if (sz >= 84) {
        memcpy(&n, &d[80], 4);
        if (84 + (uint64_t)n * 50 == sz) bin = true;
    }
    bool solid = false;
    {
        size_t i = 0;
        while (i < sz && i < 64 && (d[i] == ' ' || d[i] == '\t' || d[i] == '\r' || d[i] == '\n' || d[i] == 0xEF || d[i] == 0xBB || d[i] == 0xBF)) i++;
        solid = i + 5 <= sz && _strnicmp((const char*)&d[i], "solid", 5) == 0;
    }
    if (!bin && !solid && sz >= 84) {            // truncated / padded binary
        n = (uint32_t)std::min<uint64_t>(n, (sz - 84) / 50);
        bin = n > 0;
    }
    if (bin) {
        m.pos.resize((size_t)n * 9);
        for (uint32_t i = 0; i < n; i++) memcpy(&m.pos[(size_t)i * 9], &d[84 + (size_t)i * 50 + 12], 36);
        m.kind = "STL";
        Finish(m);
        return n > 0;
    }
    if (!solid) return false;
    std::string s((const char*)d.data(), d.size());
    const char* p = s.c_str();
    const char* endp = p + s.size();
    float v[9];
    int k = 0;
    while ((p = strstr(p, "vertex")) != nullptr && p < endp) {
        p += 6;
        for (int c = 0; c < 3; c++) {
            char* e;
            double x = strtod(p, &e);
            if (e == p) return false;
            p = e;
            v[k * 3 + c] = (float)x;
        }
        if (++k == 3) { m.pos.insert(m.pos.end(), v, v + 9); k = 0; }
    }
    m.kind = "STL";
    Finish(m);
    return m.tris() > 0;
}

// ------------------------------------------------------------------ inflate (RFC1951)
struct Huff { short count[16]; short symbol[320]; };
struct Inf {
    const uint8_t* in; size_t inlen, incnt; int bitbuf, bitcnt; std::vector<uint8_t>& out;
    Inf(const uint8_t* i, size_t n, std::vector<uint8_t>& o) : in(i), inlen(n), incnt(0), bitbuf(0), bitcnt(0), out(o) {}
    int bits(int need) {
        long val = bitbuf;
        while (bitcnt < need) {
            if (incnt == inlen) throw 1;
            val |= (long)in[incnt++] << bitcnt;
            bitcnt += 8;
        }
        bitbuf = (int)(val >> need);
        bitcnt -= need;
        return (int)(val & ((1L << need) - 1));
    }
    int decode(const Huff& h) {
        int code = 0, first = 0, index = 0;
        for (int len = 1; len <= 15; len++) {
            code |= bits(1);
            int count = h.count[len];
            if (code - count < first) return h.symbol[index + (code - first)];
            index += count; first += count; first <<= 1; code <<= 1;
        }
        throw 1;
    }
    static int construct(Huff& h, const short* length, int n) {
        for (int l = 0; l <= 15; l++) h.count[l] = 0;
        for (int s = 0; s < n; s++) h.count[length[s]]++;
        if (h.count[0] == n) return 0;
        int left = 1;
        for (int l = 1; l <= 15; l++) { left <<= 1; left -= h.count[l]; if (left < 0) return left; }
        short offs[16];
        offs[1] = 0;
        for (int l = 1; l < 15; l++) offs[l + 1] = offs[l] + h.count[l];
        for (int s = 0; s < n; s++) if (length[s] != 0) h.symbol[offs[length[s]]++] = (short)s;
        return left;
    }
    void codes(const Huff& lc, const Huff& dc) {
        static const short lens[29] = {3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
        static const short lext[29] = {0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
        static const short dists[30] = {1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
        static const short dext[30] = {0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
        int sym;
        do {
            sym = decode(lc);
            if (sym < 256) out.push_back((uint8_t)sym);
            else if (sym > 256) {
                sym -= 257;
                if (sym >= 29) throw 1;
                int len = lens[sym] + bits(lext[sym]);
                int ds = decode(dc);
                if (ds >= 30) throw 1;
                size_t dist = (size_t)dists[ds] + bits(dext[ds]);
                if (dist > out.size()) throw 1;
                size_t from = out.size() - dist;
                for (int i = 0; i < len; i++) out.push_back(out[from + i]);
            }
        } while (sym != 256);
    }
    void stored() {
        bitbuf = 0; bitcnt = 0;
        if (incnt + 4 > inlen) throw 1;
        unsigned len = in[incnt] | (in[incnt + 1] << 8);
        incnt += 4;
        if (incnt + len > inlen) throw 1;
        out.insert(out.end(), in + incnt, in + incnt + len);
        incnt += len;
    }
    void fixed() {
        short lengths[288];
        int s = 0;
        for (; s < 144; s++) lengths[s] = 8;
        for (; s < 256; s++) lengths[s] = 9;
        for (; s < 280; s++) lengths[s] = 7;
        for (; s < 288; s++) lengths[s] = 8;
        Huff lc, dc;
        construct(lc, lengths, 288);
        for (s = 0; s < 30; s++) lengths[s] = 5;
        construct(dc, lengths, 30);
        codes(lc, dc);
    }
    void dynamic() {
        static const short order[19] = {16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
        short lengths[320];
        int nlen = bits(5) + 257, ndist = bits(5) + 1, ncode = bits(4) + 4;
        if (nlen > 286 || ndist > 30) throw 1;
        int idx;
        for (idx = 0; idx < ncode; idx++) lengths[order[idx]] = (short)bits(3);
        for (; idx < 19; idx++) lengths[order[idx]] = 0;
        Huff lc, dc;
        if (construct(lc, lengths, 19) != 0) throw 1;
        idx = 0;
        while (idx < nlen + ndist) {
            int sym = decode(lc);
            if (sym < 16) lengths[idx++] = (short)sym;
            else {
                int len = 0;
                if (sym == 16) { if (idx == 0) throw 1; len = lengths[idx - 1]; sym = 3 + bits(2); }
                else if (sym == 17) sym = 3 + bits(3);
                else sym = 11 + bits(7);
                if (idx + sym > nlen + ndist) throw 1;
                while (sym--) lengths[idx++] = (short)len;
            }
        }
        if (lengths[256] == 0) throw 1;
        int e = construct(lc, lengths, nlen);
        if (e < 0 || (e > 0 && nlen - lc.count[0] != 1)) throw 1;
        e = construct(dc, lengths + nlen, ndist);
        if (e < 0 || (e > 0 && ndist - dc.count[0] != 1)) throw 1;
        codes(lc, dc);
    }
    void run() {
        int last;
        do {
            last = bits(1);
            int type = bits(2);
            if (type == 0) stored(); else if (type == 1) fixed(); else if (type == 2) dynamic(); else throw 1;
        } while (!last);
    }
};

// ------------------------------------------------------------------ zip
struct ZEnt { std::string name; uint32_t method, csize, usize, off; };
static uint32_t U16(const uint8_t* p) { return p[0] | (p[1] << 8); }
static uint32_t U32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

static bool ZipList(const std::vector<uint8_t>& d, std::vector<ZEnt>& out) {
    if (d.size() < 22) return false;
    size_t i = d.size() - 22, lim = d.size() > 22 + 65535 ? d.size() - 22 - 65535 : 0;
    for (;; i--) {
        if (U32(&d[i]) == 0x06054b50) break;
        if (i == lim) return false;
    }
    uint32_t cnt = U16(&d[i + 10]);
    size_t p = U32(&d[i + 16]);
    for (uint32_t k = 0; k < cnt; k++) {
        if (p + 46 > d.size() || U32(&d[p]) != 0x02014b50) return false;
        ZEnt e;
        e.method = U16(&d[p + 10]); e.csize = U32(&d[p + 20]); e.usize = U32(&d[p + 24]);
        uint32_t nl = U16(&d[p + 28]), xl = U16(&d[p + 30]), cl = U16(&d[p + 32]);
        e.off = U32(&d[p + 42]);
        if (p + 46 + nl > d.size()) return false;
        e.name.assign((const char*)&d[p + 46], nl);
        out.push_back(e);
        p += 46 + nl + xl + cl;
    }
    return true;
}

static bool ZipExtract(const std::vector<uint8_t>& d, const ZEnt& e, std::vector<uint8_t>& out) {
    if ((size_t)e.off + 30 > d.size() || U32(&d[e.off]) != 0x04034b50) return false;
    size_t data = (size_t)e.off + 30 + U16(&d[e.off + 26]) + U16(&d[e.off + 28]);
    if (data + e.csize > d.size()) return false;
    out.clear();
    if (e.method == 0) { out.assign(d.begin() + data, d.begin() + data + e.csize); return true; }
    if (e.method != 8) return false;
    out.reserve(e.usize);
    try { Inf inf(&d[data], e.csize, out); inf.run(); } catch (...) { return false; }
    return true;
}

// ------------------------------------------------------------------ 3MF
struct Mat { double a[12]; };   // m00 m01 m02 m10 m11 m12 m20 m21 m22 m30 m31 m32 (row vectors)
static Mat Ident() { return Mat{{1,0,0, 0,1,0, 0,0,1, 0,0,0}}; }
static Mat Mul(const Mat& A, const Mat& B) {   // apply A, then B
    Mat R;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            double s = 0;
            for (int k = 0; k < 3; k++) s += A.a[i * 3 + k] * B.a[k * 3 + j];
            R.a[i * 3 + j] = s;
        }
    for (int j = 0; j < 3; j++) {
        double s = B.a[9 + j];
        for (int k = 0; k < 3; k++) s += A.a[9 + k] * B.a[k * 3 + j];
        R.a[9 + j] = s;
    }
    return R;
}
static double Det(const Mat& M) {
    const double* a = M.a;
    return a[0] * (a[4] * a[8] - a[5] * a[7]) - a[1] * (a[3] * a[8] - a[5] * a[6]) + a[2] * (a[3] * a[7] - a[4] * a[6]);
}

struct Comp { std::string key; Mat m; };
struct Obj { std::vector<float> v; std::vector<uint32_t> t; std::vector<uint32_t> tc; std::vector<Comp> comps; std::string defGroup; uint32_t defIdx = 0; };   // tc: 3 packed colors per triangle (0 = none)
struct Item { std::string key; Mat m; };
struct Ctx { std::map<std::string, Obj> objs; std::vector<Item> items; std::map<std::string, std::vector<uint32_t>> groups; };

static std::string NormPath(std::string s) {
    for (auto& c : s) if (c == '\\') c = '/';
    while (!s.empty() && s[0] == '/') s.erase(0, 1);
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

// find attribute `name` (namespace prefix ignored) in tag text; returns pointer to value start or null
static const char* Attr(const char* s, const char* end, const char* name, size_t* vlen = nullptr) {
    size_t nl = strlen(name);
    const char* p = s;
    while (p < end && !isspace((unsigned char)*p) && *p != '/') p++;   // skip tag name
    while (p < end) {
        while (p < end && (isspace((unsigned char)*p) || *p == '/')) p++;
        const char* an = p;
        while (p < end && *p != '=' && !isspace((unsigned char)*p)) p++;
        size_t al = p - an;
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p >= end || *p != '=') { if (p >= end) return nullptr; continue; }
        p++;
        while (p < end && isspace((unsigned char)*p)) p++;
        if (p >= end || (*p != '"' && *p != '\'')) return nullptr;
        char q = *p++;
        const char* vs = p;
        while (p < end && *p != q) p++;
        size_t vl = p - vs;
        if (p < end) p++;
        bool match = al == nl && memcmp(an, name, nl) == 0;
        if (!match && al > nl && an[al - nl - 1] == ':' && memcmp(an + al - nl, name, nl) == 0) match = true;
        if (match) { if (vlen) *vlen = vl; return vs; }
    }
    return nullptr;
}

static bool ParseTransform(const char* v, Mat& m) {
    if (!v) return false;
    for (int i = 0; i < 12; i++) {
        char* e;
        m.a[i] = strtod(v, &e);
        if (e == v) return false;
        v = e;
    }
    return true;
}

static uint32_t ParseColor(const char* v) {     // "#RRGGBB" or "#RRGGBBAA" -> 0xFFRRGGBB
    if (!v || *v != '#') return 0;
    char* e;
    unsigned long x = strtoul(v + 1, &e, 16);
    size_t len = (size_t)(e - (v + 1));
    if (len == 8) x >>= 8; else if (len != 6) return 0;
    return 0xFF000000u | (uint32_t)x;
}

static uint32_t GroupColor(const Ctx& c, const std::string& group, uint32_t idx) {
    if (group.empty()) return 0;
    auto it = c.groups.find(group);
    return it != c.groups.end() && idx < it->second.size() ? it->second[idx] : 0;
}

static void ParseModelXml(const std::string& x, const std::string& file, Ctx& c) {
    size_t i = 0;
    Obj* cur = nullptr;
    std::vector<uint32_t>* curGroup = nullptr;
    const char* base = x.c_str();
    while ((i = x.find('<', i)) != std::string::npos) {
        if (x.compare(i, 4, "<!--") == 0) { i = x.find("-->", i); if (i == std::string::npos) break; i += 3; continue; }
        if (i + 1 >= x.size()) break;
        if (x[i + 1] == '?' || x[i + 1] == '!') { i = x.find('>', i); if (i == std::string::npos) break; i++; continue; }
        size_t e = i + 1;
        char q = 0;
        while (e < x.size()) {
            char ch = x[e];
            if (q) { if (ch == q) q = 0; }
            else if (ch == '"' || ch == '\'') q = ch;
            else if (ch == '>') break;
            e++;
        }
        if (e >= x.size()) break;
        const char* s = base + i + 1;
        const char* end = base + e;
        i = e + 1;
        bool closing = *s == '/';
        const char* nm = closing ? s + 1 : s;
        const char* ne = nm;
        while (ne < end && !isspace((unsigned char)*ne) && *ne != '/') ne++;
        const char* col = nm;
        for (const char* t = nm; t < ne; t++) if (*t == ':') col = t + 1;
        std::string name(col, ne - col);
        bool selfclose = end > s && end[-1] == '/';
        if (closing) { if (name == "object") cur = nullptr; else if (name == "basematerials" || name == "colorgroup") curGroup = nullptr; continue; }
        if (name == "vertex") {
            if (!cur) continue;
            const char *px = Attr(s, end, "x"), *py = Attr(s, end, "y"), *pz = Attr(s, end, "z");
            if (!px || !py || !pz) continue;
            cur->v.push_back((float)strtod(px, nullptr));
            cur->v.push_back((float)strtod(py, nullptr));
            cur->v.push_back((float)strtod(pz, nullptr));
        } else if (name == "triangle") {
            if (!cur) continue;
            const char *a = Attr(s, end, "v1"), *b = Attr(s, end, "v2"), *d = Attr(s, end, "v3");
            if (!a || !b || !d) continue;
            cur->t.push_back((uint32_t)strtoul(a, nullptr, 10));
            cur->t.push_back((uint32_t)strtoul(b, nullptr, 10));
            cur->t.push_back((uint32_t)strtoul(d, nullptr, 10));
            std::string g = cur->defGroup;
            uint32_t i1 = cur->defIdx, i2 = i1, i3 = i1;
            size_t pl;
            if (const char* pp = Attr(s, end, "pid", &pl)) g = file + "|" + std::string(pp, pl);
            if (const char* q1 = Attr(s, end, "p1")) {
                i1 = (uint32_t)strtoul(q1, nullptr, 10); i2 = i3 = i1;
                if (const char* q2 = Attr(s, end, "p2")) i2 = (uint32_t)strtoul(q2, nullptr, 10);
                if (const char* q3 = Attr(s, end, "p3")) i3 = (uint32_t)strtoul(q3, nullptr, 10);
            }
            cur->tc.push_back(GroupColor(c, g, i1));
            cur->tc.push_back(GroupColor(c, g, i2));
            cur->tc.push_back(GroupColor(c, g, i3));
        } else if (name == "object") {
            size_t l;
            const char* id = Attr(s, end, "id", &l);
            if (!id) continue;
            cur = &c.objs[file + "|" + std::string(id, l)];
            size_t gl;
            if (const char* pg = Attr(s, end, "pid", &gl)) {
                cur->defGroup = file + "|" + std::string(pg, gl);
                if (const char* pi = Attr(s, end, "pindex")) cur->defIdx = (uint32_t)strtoul(pi, nullptr, 10);
            }
            if (selfclose) cur = nullptr;
        } else if (name == "basematerials" || name == "colorgroup") {
            size_t l;
            const char* id = Attr(s, end, "id", &l);
            curGroup = id && !selfclose ? &c.groups[file + "|" + std::string(id, l)] : nullptr;
        } else if (name == "base" || name == "color") {
            if (!curGroup) continue;
            curGroup->push_back(ParseColor(Attr(s, end, name == "base" ? "displaycolor" : "color")));
        } else if (name == "component" || name == "item") {
            size_t l;
            const char* id = Attr(s, end, "objectid", &l);
            if (!id) continue;
            size_t pl;
            const char* pp = Attr(s, end, "path", &pl);
            std::string key = (pp ? NormPath(std::string(pp, pl)) : file) + "|" + std::string(id, l);
            Mat m = Ident();
            ParseTransform(Attr(s, end, "transform"), m);
            if (name == "component") { if (cur) cur->comps.push_back({key, m}); }
            else c.items.push_back({key, m});
        }
    }
}

static void Emit(const Ctx& c, const std::string& key, const Mat& M, int depth, Model& m) {
    if (depth > 32) return;
    auto it = c.objs.find(key);
    if (it == c.objs.end()) return;
    const Obj& o = it->second;
    if (!o.t.empty() && !o.v.empty()) {
        size_t nv = o.v.size() / 3;
        std::vector<float> tv(nv * 3);
        for (size_t i = 0; i < nv; i++) {
            double x = o.v[i * 3], y = o.v[i * 3 + 1], z = o.v[i * 3 + 2];
            const double* a = M.a;
            tv[i * 3]     = (float)(x * a[0] + y * a[3] + z * a[6] + a[9]);
            tv[i * 3 + 1] = (float)(x * a[1] + y * a[4] + z * a[7] + a[10]);
            tv[i * 3 + 2] = (float)(x * a[2] + y * a[5] + z * a[8] + a[11]);
        }
        bool flip = Det(M) < 0;
        for (size_t t = 0; t + 2 < o.t.size(); t += 3) {
            uint32_t i0 = o.t[t], i1 = o.t[t + 1], i2 = o.t[t + 2];
            if (i0 >= nv || i1 >= nv || i2 >= nv) continue;
            size_t ti = t / 3;
            uint32_t c0 = 0, c1 = 0, c2 = 0;
            if (ti * 3 + 2 < o.tc.size()) { c0 = o.tc[ti * 3]; c1 = o.tc[ti * 3 + 1]; c2 = o.tc[ti * 3 + 2]; }
            if (flip) { std::swap(i1, i2); std::swap(c1, c2); }
            m.pos.insert(m.pos.end(), &tv[i0 * 3], &tv[i0 * 3] + 3);
            m.pos.insert(m.pos.end(), &tv[i1 * 3], &tv[i1 * 3] + 3);
            m.pos.insert(m.pos.end(), &tv[i2 * 3], &tv[i2 * 3] + 3);
            for (uint32_t cc : {c0, c1, c2}) {
                if (cc) m.hasColor = true;
                m.col.push_back(cc ? ((cc >> 16) & 255) / 255.f : kDefR);
                m.col.push_back(cc ? ((cc >> 8) & 255) / 255.f : kDefG);
                m.col.push_back(cc ? (cc & 255) / 255.f : kDefB);
            }
        }
    }
    for (const Comp& cp : o.comps) Emit(c, cp.key, Mul(cp.m, M), depth + 1, m);
}

static bool Parse3MF(const std::vector<uint8_t>& d, Model& m) {
    std::vector<ZEnt> ents;
    if (!ZipList(d, ents)) return false;
    Ctx c;
    for (const ZEnt& e : ents) {
        std::string n = NormPath(e.name);
        if (n.size() < 6 || n.compare(n.size() - 6, 6, ".model") != 0) continue;
        std::vector<uint8_t> xml;
        if (!ZipExtract(d, e, xml)) continue;
        ParseModelXml(std::string((const char*)xml.data(), xml.size()), n, c);
    }
    if (!c.items.empty()) {
        for (const Item& it : c.items) Emit(c, it.key, it.m, 0, m);
    } else {
        for (auto& kv : c.objs) Emit(c, kv.first, Ident(), 0, m);
    }
    m.kind = "3MF";
    if (!m.hasColor) m.col.clear();
    Finish(m);
    return m.tris() > 0;
}

#ifdef WITH_STEP
bool LoadStepTriangles(const char* data, size_t size, std::vector<float>& pos, std::vector<float>& col, bool& anyColor);   // step_occt.cpp (OpenCascade)
#else
static bool LoadStepTriangles(const char*, size_t, std::vector<float>&, std::vector<float>&, bool&) { return false; }
#endif

static bool LoadModel(const wchar_t* path, Model& m) {
    std::vector<uint8_t> d;
    if (!LoadAll(path, d) || d.size() < 6) return false;
    try {
        if (d.size() > 20 && memcmp(d.data(), "ISO-10303-21", 12) == 0) {
            bool any = false;
            if (!LoadStepTriangles((const char*)d.data(), d.size(), m.pos, m.col, any)) return false;
            if (!any) m.col.clear();
            m.hasColor = any;
            m.kind = "STEP";
            Finish(m);
            return m.tris() > 0;
        }
        if (d[0] == 'P' && d[1] == 'K') return Parse3MF(d, m);
        return ParseSTL(d, m);
    } catch (...) { return false; }
}

// ------------------------------------------------------------------ viewer window
static const wchar_t* kClass = L"ms74roView3DWnd";

struct View {
    HWND hwnd = 0; HHOOK hook = 0; HDC dc = 0; HGLRC rc = 0; GLuint fontBase = 0; HFONT font = 0;
    Model m;
    float yaw = -35.f, pitch = 25.f, dist = 1.f, px = 0.f, py = 0.f, radius = 1.f, ctr[3] = {0, 0, 0};
    bool smooth = true;
    bool zoomed = false;     // user changed the zoom: stop refitting on resize
    bool quick = false;      // hosted in the Quick View panel (Ctrl+Q): never take the keyboard focus
    int hot = -1, charW = 8;
    int mode = 0;            // 0 solid, 1 solid+edges, 2 wire
    int drag = 0, lx = 0, ly = 0;
    char info[200] = "", info2[100] = "";
};

static const double kHalfFov = 17.5 * 3.14159265358979 / 180.0;

static float FitDist(View* v) {
    RECT r; GetClientRect(v->hwnd, &r);
    double aspect = r.right > 0 && r.bottom > 0 ? (double)r.right / r.bottom : 1.0;   // panel may not be laid out yet
    return (float)(v->radius / std::sin(kHalfFov) / std::min(1.0, aspect) * 1.05);
}

static void ResetView(View* v) {
    for (int k = 0; k < 3; k++) v->ctr[k] = (v->m.bmin[k] + v->m.bmax[k]) * 0.5f;
    double dx = v->m.bmax[0] - v->m.bmin[0], dy = v->m.bmax[1] - v->m.bmin[1], dz = v->m.bmax[2] - v->m.bmin[2];
    v->radius = (float)(0.5 * std::sqrt(dx * dx + dy * dy + dz * dz));
    if (v->radius <= 0) v->radius = 1.f;
    v->dist = FitDist(v);
    v->zoomed = false;
    v->yaw = -35.f; v->pitch = 25.f; v->px = v->py = 0.f;
}

// ---- on-screen buttons
struct Btn { int x1, y1, x2, y2; char label[16]; };
static int Layout(View* v, Btn* b) {
    RECT cr; GetClientRect(v->hwnd, &cr);
    static const char* modes[3] = {"Solid", "Edges", "Wire"};
    const char* labels[7] = {"Iso", "Front", "Top", "Right", modes[v->mode], v->smooth ? "Smooth" : "Flat", "Fit"};
    int x = cr.right - 8, y = 8;
    for (int i = 6; i >= 0; i--) {
        int w = (int)strlen(labels[i]) * v->charW + 16;
        if (x - w < 8 && x != cr.right - 8) { x = cr.right - 8; y += 30; }
        x -= w;
        b[i] = {x, y, x + w, y + 24, {0}};
        strcpy_s(b[i].label, labels[i]);
        x -= 6;
    }
    return 7;
}
static int HitButton(View* v, int mx, int my) {
    Btn b[7]; Layout(v, b);
    for (int i = 0; i < 7; i++) if (mx >= b[i].x1 && mx < b[i].x2 && my >= b[i].y1 && my < b[i].y2) return i;
    return -1;
}
static void SetView(View* v, float yaw, float pitch) { v->yaw = yaw; v->pitch = pitch; v->px = v->py = 0.f; }
static void DoButton(View* v, int id) {
    switch (id) {
    case 0: SetView(v, -35.f, 25.f); break;
    case 1: SetView(v, 0.f, 0.f); break;
    case 2: SetView(v, 0.f, 90.f); break;
    case 3: SetView(v, -90.f, 0.f); break;
    case 4: v->mode = (v->mode + 1) % 3; break;
    case 5: v->smooth = !v->smooth; break;
    case 6: ResetView(v); break;
    }
    InvalidateRect(v->hwnd, 0, FALSE);
}

static void Render(View* v) {
    RECT r; GetClientRect(v->hwnd, &r);
    int w = r.right, h = std::max<int>(r.bottom, 1);
    wglMakeCurrent(v->dc, v->rc);
    glViewport(0, 0, w, h);
    glClearColor(0.15f, 0.16f, 0.18f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);

    double aspect = (double)w / h;
    double nr = v->radius * 0.01, fr = (v->dist + v->radius) * 2 + v->radius * 10;
    double top = nr * std::tan(kHalfFov), right = top * aspect;
    glMatrixMode(GL_PROJECTION); glLoadIdentity();
    glFrustum(-right, right, -top, top, nr, fr);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();

    const GLfloat l0[4] = {0.4f, 0.6f, 1.f, 0.f}, l1[4] = {-0.7f, -0.2f, 0.5f, 0.f};
    const GLfloat d0[4] = {0.85f, 0.85f, 0.85f, 1.f}, d1[4] = {0.35f, 0.38f, 0.42f, 1.f}, amb[4] = {0.28f, 0.28f, 0.30f, 1.f};
    glLightfv(GL_LIGHT0, GL_POSITION, l0); glLightfv(GL_LIGHT0, GL_DIFFUSE, d0);
    glLightfv(GL_LIGHT1, GL_POSITION, l1); glLightfv(GL_LIGHT1, GL_DIFFUSE, d1);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, amb);
    glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    glEnable(GL_LIGHT0); glEnable(GL_LIGHT1);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_COLOR_MATERIAL);

    glTranslatef(v->px, v->py, -v->dist);
    glRotatef(v->pitch, 1, 0, 0);
    glRotatef(v->yaw, 0, 1, 0);
    glRotatef(-90, 1, 0, 0);                       // Z-up
    glTranslatef(-v->ctr[0], -v->ctr[1], -v->ctr[2]);

    GLsizei n = (GLsizei)(v->m.tris() * 3);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, v->m.pos.data());
    glNormalPointer(GL_FLOAT, 0, (v->smooth ? v->m.nrm : v->m.nrmFlat).data());
    if (v->mode != 2) {
        glEnable(GL_LIGHTING);
        glColor3f(kDefR, kDefG, kDefB);
        if (!v->m.col.empty()) { glEnableClientState(GL_COLOR_ARRAY); glColorPointer(3, GL_FLOAT, 0, v->m.col.data()); }
        if (v->mode == 1) { glEnable(GL_POLYGON_OFFSET_FILL); glPolygonOffset(1.f, 1.f); }
        glDrawArrays(GL_TRIANGLES, 0, n);
        glDisable(GL_POLYGON_OFFSET_FILL);
    }
    glDisableClientState(GL_COLOR_ARRAY);
    if (v->mode != 0) {
        glDisable(GL_LIGHTING);
        glColor3f(v->mode == 1 ? 0.08f : 0.75f, v->mode == 1 ? 0.1f : 0.85f, v->mode == 1 ? 0.12f : 0.95f);
        glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
        glDrawArrays(GL_TRIANGLES, 0, n);
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
    }
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);

    // overlay text
    glDisable(GL_LIGHTING); glDisable(GL_DEPTH_TEST);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrtho(0, w, 0, h, -1, 1);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    if (v->fontBase) {
        glListBase(v->fontBase - 32);
        glColor3f(0.8f, 0.82f, 0.85f);
        glRasterPos2i(8, 8);
        const char* help = "LMB rotate   RMB pan   wheel zoom";
        glCallLists((GLsizei)strlen(help), GL_UNSIGNED_BYTE, help);
        Btn b[7]; Layout(v, b);
        int bottom = 0;
        for (int i = 0; i < 7; i++) bottom = std::max(bottom, b[i].y2);
        // info text sits below the buttons (narrow Quick View panels wrap the buttons into several rows)
        char one[300];
        _snprintf_s(one, sizeof one, _TRUNCATE, "%s   %s", v->info, v->info2);
        int ty = h - bottom - 20;
        if ((int)strlen(one) * v->charW + 16 <= w) {
            glRasterPos2i(8, ty); glCallLists((GLsizei)strlen(one), GL_UNSIGNED_BYTE, one);
        } else {
            glRasterPos2i(8, ty); glCallLists((GLsizei)strlen(v->info), GL_UNSIGNED_BYTE, v->info);
            glRasterPos2i(8, ty - 16); glCallLists((GLsizei)strlen(v->info2), GL_UNSIGNED_BYTE, v->info2);
        }
        for (int i = 0; i < 7; i++) {
            if (v->hot == i) glColor3f(0.36f, 0.43f, 0.55f); else glColor3f(0.22f, 0.25f, 0.31f);
            glRecti(b[i].x1, h - b[i].y2, b[i].x2, h - b[i].y1);
            glColor3f(0.45f, 0.5f, 0.58f);
            glBegin(GL_LINE_LOOP);
            glVertex2i(b[i].x1, h - b[i].y2); glVertex2i(b[i].x2 - 1, h - b[i].y2);
            glVertex2i(b[i].x2 - 1, h - b[i].y1 - 1); glVertex2i(b[i].x1, h - b[i].y1 - 1);
            glEnd();
            glColor3f(0.92f, 0.94f, 0.97f);
            glRasterPos2i(b[i].x1 + 8, h - b[i].y1 - 17);
            glCallLists((GLsizei)strlen(b[i].label), GL_UNSIGNED_BYTE, b[i].label);
        }
    }
    SwapBuffers(v->dc);
}

static bool InitGL(View* v) {
    v->dc = GetDC(v->hwnd);
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize = sizeof pfd; pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA; pfd.cColorBits = 32; pfd.cDepthBits = 24; pfd.iLayerType = PFD_MAIN_PLANE;
    int pf = ChoosePixelFormat(v->dc, &pfd);
    if (!pf || !SetPixelFormat(v->dc, pf, &pfd)) return false;
    v->rc = wglCreateContext(v->dc);
    if (!v->rc || !wglMakeCurrent(v->dc, v->rc)) return false;
    v->font = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, FIXED_PITCH, L"Consolas");
    if (v->font) {
        HGDIOBJ old = SelectObject(v->dc, v->font);
        GLuint base = glGenLists(96);
        if (wglUseFontBitmapsA(v->dc, 32, 96, base)) v->fontBase = base;
        SIZE sz; if (GetTextExtentPoint32A(v->dc, "M", 1, &sz) && sz.cx > 0) v->charW = sz.cx;
        SelectObject(v->dc, old);
    }
    return true;
}

static bool HandleKey(View* v, WPARAM wp) {
    switch (wp) {
    case 'W': v->mode = (v->mode + 1) % 3; break;
    case 'S': v->smooth = !v->smooth; break;
    case 'F': case VK_HOME: ResetView(v); break;
    case VK_LEFT: v->yaw -= 10; break;
    case VK_RIGHT: v->yaw += 10; break;
    case VK_UP: v->pitch = std::max(-90.f, v->pitch - 10); break;
    case VK_DOWN: v->pitch = std::min(90.f, v->pitch + 10); break;
    case VK_ADD: case VK_OEM_PLUS: v->zoomed = true; v->dist = std::max(v->radius * 0.05f, v->dist * 0.9f); break;
    case VK_SUBTRACT: case VK_OEM_MINUS: v->zoomed = true; v->dist = std::min(v->radius * 80.f, v->dist / 0.9f); break;
    default: return false;
    }
    InvalidateRect(v->hwnd, 0, FALSE);
    return true;
}

static void DebugLog(const char* fmt, ...) {      // only when %TEMP%\view3d_debug.flag exists
    wchar_t flag[MAX_PATH];
    if (!GetTempPathW(MAX_PATH, flag)) return;
    wcscat_s(flag, L"view3d_debug.flag");
    if (GetFileAttributesW(flag) == INVALID_FILE_ATTRIBUTES) return;
    wchar_t logp[MAX_PATH]; GetTempPathW(MAX_PATH, logp); wcscat_s(logp, L"view3d_debug.log");
    FILE* f = _wfopen(logp, L"a"); if (!f) return;
    va_list ap; va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap); fputc('\n', f); fclose(f);
}

static bool IsOurWindow(HWND h) {
    wchar_t cls[40];
    return h && GetClassNameW(h, cls, 40) && wcscmp(cls, kClass) == 0;
}

// The host may swallow keys (shortcuts) before they reach the focused window; a message hook sees them first.
static LRESULT CALLBACK GetMsgProc(int code, WPARAM wp, LPARAM lp) {
    if (code == HC_ACTION && wp == PM_REMOVE) {
        MSG* m = (MSG*)lp;
        if (m->message == WM_KEYDOWN) {
            wchar_t fc[40] = L"?", mc[40] = L"?";
            HWND f = GetFocus();
            if (f) GetClassNameW(f, fc, 40);
            if (m->hwnd) GetClassNameW(m->hwnd, mc, 40);
            DebugLog("key %02X msg.hwnd=%p [%ls] focus=%p [%ls]", (unsigned)m->wParam, m->hwnd, mc, f, fc);
            if (IsOurWindow(m->hwnd)) {
                View* v = (View*)GetWindowLongPtrW(m->hwnd, GWLP_USERDATA);
                if (v && HandleKey(v, m->wParam)) m->message = WM_NULL;
            }
        }
    }
    return CallNextHookEx(0, code, wp, lp);
}

static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    View* v = (View*)GetWindowLongPtrW(h, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        v = (View*)((CREATESTRUCTW*)lp)->lpCreateParams;
        v->hwnd = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)v);
        if (!InitGL(v)) return -1;
        ResetView(v);
        if (!v->quick) {
            v->hook = SetWindowsHookExW(WH_GETMESSAGE, GetMsgProc, g_inst, GetCurrentThreadId());
            SetTimer(h, 1, 100, 0);
        }          // Lister may take the focus back right after ListLoad returns
        return 0;
    }
    case WM_DESTROY:
        if (v) {
            if (v->hook) { UnhookWindowsHookEx(v->hook); v->hook = 0; }
            if (v->rc) { wglMakeCurrent(v->dc, v->rc); if (v->fontBase) glDeleteLists(v->fontBase, 96); wglMakeCurrent(0, 0); wglDeleteContext(v->rc); v->rc = 0; }
            if (v->dc) { ReleaseDC(h, v->dc); v->dc = 0; }
            if (v->font) { DeleteObject(v->font); v->font = 0; }
        }
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_TIMER:
        KillTimer(h, 1);
        if (GetFocus() != h) SetFocus(h);
        return 0;
    case WM_MOUSEACTIVATE:
        if (v->quick) return MA_NOACTIVATE;   // leave the focus in the file panel
        SetFocus(h); return MA_ACTIVATE;
    case WM_PAINT: {
        PAINTSTRUCT ps; BeginPaint(h, &ps);
        if (v && v->rc) Render(v);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_SIZE:
        if (v && !v->zoomed) v->dist = FitDist(v);
        InvalidateRect(h, 0, FALSE); return 0;
    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN: case WM_MBUTTONDOWN:
        if (msg == WM_LBUTTONDOWN) {
            int hb = HitButton(v, (short)LOWORD(lp), (short)HIWORD(lp));
            if (hb >= 0) { DoButton(v, hb); return 0; }
        }
        if (!v->quick) SetFocus(h);
        SetCapture(h);
        v->drag = msg == WM_LBUTTONDOWN ? 1 : 2;
        v->lx = (short)LOWORD(lp); v->ly = (short)HIWORD(lp);
        return 0;
    case WM_LBUTTONUP: case WM_RBUTTONUP: case WM_MBUTTONUP:
        v->drag = 0; ReleaseCapture();
        return 0;
    case WM_LBUTTONDBLCLK: {
        int hb = HitButton(v, (short)LOWORD(lp), (short)HIWORD(lp));
        if (hb >= 0) DoButton(v, hb); else { ResetView(v); InvalidateRect(h, 0, FALSE); }
        return 0;
    }
    case WM_MOUSEMOVE:
        if (!v->quick && GetFocus() != h) SetFocus(h);   // keys (W, F, arrows, +/-) only reach us when we have the focus (Lister only)
        {
            int hb = HitButton(v, (short)LOWORD(lp), (short)HIWORD(lp));
            if (hb != v->hot) { v->hot = hb; InvalidateRect(h, 0, FALSE); }
        }
        if (v->drag) {
            int x = (short)LOWORD(lp), y = (short)HIWORD(lp), dx = x - v->lx, dy = y - v->ly;
            v->lx = x; v->ly = y;
            if (v->drag == 1) {
                v->yaw += dx * 0.5f;
                v->pitch = std::max(-90.f, std::min(90.f, v->pitch + dy * 0.5f));
            } else {
                RECT r; GetClientRect(h, &r);
                float k = (float)(2 * v->dist * std::tan(kHalfFov) / std::max<LONG>(r.bottom, 1));
                v->px += dx * k; v->py -= dy * k;
            }
            InvalidateRect(h, 0, FALSE);
        }
        return 0;
    case WM_MOUSEWHEEL: {
        int d = GET_WHEEL_DELTA_WPARAM(wp);
        v->zoomed = true;
        v->dist = (float)(v->dist * std::pow(0.9, d / 120.0));
        v->dist = std::max(v->radius * 0.05f, std::min(v->radius * 80.f, v->dist));
        InvalidateRect(h, 0, FALSE);
        return 0;
    }
    case WM_GETDLGCODE: return DLGC_WANTARROWS | DLGC_WANTCHARS;
    case WM_KEYDOWN:
        if (!v->quick && HandleKey(v, wp)) return 0;
        PostMessageW(GetParent(h), msg, wp, lp);   // ESC, N/P, F-keys ... belong to the Lister
        return 0;
    case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP:
        PostMessageW(GetParent(h), msg, wp, lp);
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

// ------------------------------------------------------------------ Lister plugin API
extern "C" {

HWND __stdcall ListLoadW(HWND parent, WCHAR* file, int /*flags*/) {
    View* v = new View;
    bool loaded = LoadModel(file, v->m);
    {
        RECT pr = {}; GetClientRect(parent, &pr);
        DebugLog("load %ls : %s, %u triangles, panel %ld x %ld", file, loaded ? "ok" : "FAILED", (unsigned)v->m.tris(), pr.right, pr.bottom);
    }
    if (!loaded) { delete v; return NULL; }
    {   // Ctrl+Q panel lives inside the main window; the real Lister is its own "TLister" window
        wchar_t cls[64] = L"";
        HWND root = GetAncestor(parent, GA_ROOT);
        if (root) GetClassNameW(root, cls, 64);
        v->quick = wcscmp(cls, L"TTOTAL_CMD") == 0;
    }
    _snprintf_s(v->info, sizeof v->info, _TRUNCATE, "%s   %u triangles", v->m.kind.c_str(), (unsigned)v->m.tris());
    _snprintf_s(v->info2, sizeof v->info2, _TRUNCATE, "%.2f x %.2f x %.2f",
                v->m.bmax[0] - v->m.bmin[0], v->m.bmax[1] - v->m.bmin[1], v->m.bmax[2] - v->m.bmin[2]);
    static bool reg = false;
    if (!reg) {
        WNDCLASSW wc = {};
        wc.style = CS_OWNDC | CS_DBLCLKS;
        wc.lpfnWndProc = WndProc;
        wc.hInstance = g_inst;
        wc.hCursor = LoadCursorW(0, (LPCWSTR)IDC_ARROW);
        wc.lpszClassName = kClass;
        RegisterClassW(&wc);
        reg = true;
    }
    RECT r; GetClientRect(parent, &r);
    HWND h = CreateWindowExW(0, kClass, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN,
                             0, 0, r.right, r.bottom, parent, 0, g_inst, v);
    if (!h) { delete v; return NULL; }
    if (!v->quick) SetFocus(h);
    return h;
}

HWND __stdcall ListLoad(HWND parent, char* file, int flags) {
    WCHAR w[MAX_PATH * 2];
    if (!MultiByteToWideChar(CP_ACP, 0, file, -1, w, MAX_PATH * 2)) return NULL;
    return ListLoadW(parent, w, flags);
}

void __stdcall ListCloseWindow(HWND h) {
    View* v = (View*)GetWindowLongPtrW(h, GWLP_USERDATA);
    DestroyWindow(h);
    delete v;
}

int __stdcall ListGetDetectString(char* detect, int maxlen) {
#ifdef WITH_STEP
    strncpy_s(detect, maxlen, "EXT=\"STL\" | EXT=\"3MF\" | EXT=\"STEP\" | EXT=\"STP\"", _TRUNCATE);
#else
    strncpy_s(detect, maxlen, "EXT=\"STL\" | EXT=\"3MF\"", _TRUNCATE);
#endif
    return 0;
}

}
