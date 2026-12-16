#include <vector>
#include <map>
#include <cstdio>
#include <string>
#include <fstream>
#include <sstream>
bool LoadStepTriangles(const char*, size_t, std::vector<float>&, std::vector<float>&, bool&);
int main(int, char** argv) {
    std::ifstream f(argv[1], std::ios::binary); std::stringstream ss; ss << f.rdbuf(); std::string s = ss.str();
    std::vector<float> pos, col; bool any = false;
    bool ok = LoadStepTriangles(s.data(), s.size(), pos, col, any);
    std::map<std::string, int> cnt;
    for (size_t i = 0; i + 2 < col.size(); i += 3) { char b[64]; sprintf(b, "%.2f %.2f %.2f", col[i], col[i+1], col[i+2]); cnt[b]++; }
    printf("ok=%d any=%d tris=%zu\n", ok, any, pos.size() / 9);
    for (auto& kv : cnt) printf("  color %s : %d vertices\n", kv.first.c_str(), kv.second);
}
