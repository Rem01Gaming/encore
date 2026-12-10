/*
 * Copyright (C) 2024-2026 Rem01Gaming
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <dlfcn.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <unistd.h>

#include "GameRegistry.hpp"

#include <rapidjson/document.h>
#include <rapidjson/error/en.h>
#include <rapidjson/filereadstream.h>
#include <rapidjson/prettywriter.h>
#include <rapidjson/stringbuffer.h>

namespace fs = std::filesystem;

bool GameRegistry::load_from_json(const std::string &filename) {
    if (!fs::exists(filename)) {
        LOGE_TAG("GameRegistry", "{}: File not found", filename);
        return false;
    }

    FILE *fp = fopen(filename.c_str(), "rb");
    if (!fp) {
        LOGE_TAG("GameRegistry", "{}: {}", filename, strerror(errno));
        return false;
    }

    char readBuffer[65536];
    rapidjson::FileReadStream is(fp, readBuffer, sizeof(readBuffer));

    rapidjson::Document doc;
    doc.ParseStream(is);
    fclose(fp);

    if (doc.HasParseError()) {
        LOGE_TAG("GameRegistry", "{}: parse error: {} (Offset: {})",
                 filename, rapidjson::GetParseError_En(doc.GetParseError()), doc.GetErrorOffset());
        return false;
    }

    if (!doc.IsObject()) {
        LOGE_TAG("GameRegistry", "{}: root is not an object", filename);
        return false;
    }

    std::vector <EncoreGameList> new_list;
    new_list.reserve(doc.MemberCount());

    for (auto it = doc.MemberBegin(); it != doc.MemberEnd(); ++it) {
        if (!it->name.IsString()) {
            LOGE_TAG("GameRegistry", "Skipping non-string key in gamelist");
            continue;
        }

        if (!it->value.IsObject()) {
            LOGE_TAG("GameRegistry", "Value for {} is not an object, skipping", it->name.GetString());
            continue;
        }

        const rapidjson::Value &game_obj = it->value;
        EncoreGameList game;
        game.package_name = it->name.GetString();

        if (game.package_name.empty()) {
            LOGE_TAG("GameRegistry", "Empty package name found, skipping");
            continue;
        }

        if (game_obj.HasMember("lite_mode") && game_obj["lite_mode"].IsBool()) {
            game.lite_mode = game_obj["lite_mode"].GetBool();
        } else {
            game.lite_mode = false;
        }

        if (game_obj.HasMember("enable_dnd") && game_obj["enable_dnd"].IsBool()) {
            game.enable_dnd = game_obj["enable_dnd"].GetBool();
        } else {
            game.enable_dnd = false;
        }

        new_list.push_back(std::move(game));
    }

    update_gamelist(new_list);
    LOGI_TAG("GameRegistry", "Loaded gamelist from {}", filename);
    return true;
}

// ---------------------------------------------------------------------------
// Native game detection (APK manifest based, no JVM / no shell fork).
//
// A package is considered a game when its <application> tag in the binary
// AndroidManifest.xml declares:
//   - android:appCategory="game"  (res id 0x01010545, value 0)
//   - android:isGame="true"       (res id 0x010103f4, boolean != 0)
//
// Approach adapted from AstralOpt's game_detect.rs (GPLv3, Zexshia).
// ---------------------------------------------------------------------------
namespace {

constexpr const char *ANDROID_NS = "http://schemas.android.com/apk/res/android";
constexpr uint32_t ANDROID_IS_GAME_ATTR = 0x010103f4;
constexpr uint32_t ANDROID_APP_CATEGORY_ATTR = 0x01010545;
constexpr uint64_t MAX_MANIFEST_BYTES = 4ULL * 1024 * 1024;

constexpr uint16_t CHUNK_STRING_POOL = 0x0001;
constexpr uint16_t CHUNK_XML = 0x0003;
constexpr uint16_t CHUNK_XML_RESOURCE_MAP = 0x0180;
constexpr uint16_t CHUNK_XML_START_ELEMENT = 0x0102;

using Bytes = std::vector<uint8_t>;

bool u16at(const Bytes &b, size_t off, uint16_t &out) {
    if (off > b.size() || b.size() - off < 2) return false;
    out = static_cast<uint16_t>(b[off] | (b[off + 1] << 8));
    return true;
}

bool u32at(const Bytes &b, size_t off, uint32_t &out) {
    if (off > b.size() || b.size() - off < 4) return false;
    out = static_cast<uint32_t>(b[off]) | (static_cast<uint32_t>(b[off + 1]) << 8) |
          (static_cast<uint32_t>(b[off + 2]) << 16) | (static_cast<uint32_t>(b[off + 3]) << 24);
    return true;
}

// ---- raw deflate through libz.so (loaded dynamically) ----

struct ZStream {
    const uint8_t *next_in;
    unsigned int avail_in;
    unsigned long total_in;
    uint8_t *next_out;
    unsigned int avail_out;
    unsigned long total_out;
    const char *msg;
    void *state;
    void *zalloc;
    void *zfree;
    void *opaque;
    int data_type;
    unsigned long adler;
    unsigned long reserved;
};

struct Zlib {
    int (*init2)(ZStream *, int, const char *, int) = nullptr;
    int (*inflate)(ZStream *, int) = nullptr;
    int (*end)(ZStream *) = nullptr;
    const char *version = nullptr;
};

const Zlib *get_zlib() {
    static Zlib z;
    static bool ok = [] {
        void *h = dlopen("libz.so", RTLD_NOW);
        if (!h) h = dlopen("libz.so.1", RTLD_NOW);
        if (!h) {
            LOGE_TAG("GameRegistry", "libz.so unavailable");
            return false;
        }
        void *init2 = dlsym(h, "inflateInit2_");
        void *infl = dlsym(h, "inflate");
        void *end = dlsym(h, "inflateEnd");
        void *ver = dlsym(h, "zlibVersion");
        if (!init2 || !infl || !end || !ver) return false;
        z.init2 = reinterpret_cast<int (*)(ZStream *, int, const char *, int)>(init2);
        z.inflate = reinterpret_cast<int (*)(ZStream *, int)>(infl);
        z.end = reinterpret_cast<int (*)(ZStream *)>(end);
        z.version = reinterpret_cast<const char *(*)()>(ver)();
        return true;
    }();
    return ok ? &z : nullptr;
}

bool inflate_raw(const Bytes &data, size_t out_len, Bytes &out) {
    const Zlib *z = get_zlib();
    if (!z || out_len == 0) return false;
    if (data.size() > UINT32_MAX || out_len > UINT32_MAX) return false;

    ZStream st;
    memset(&st, 0, sizeof(st));
    out.assign(out_len, 0);
    st.next_in = data.data();
    st.avail_in = static_cast<unsigned int>(data.size());
    st.next_out = out.data();
    st.avail_out = static_cast<unsigned int>(out.size());

    if (z->init2(&st, -15, z->version, static_cast<int>(sizeof(ZStream))) != 0) return false;
    int r = z->inflate(&st, 4); // Z_FINISH
    z->end(&st);
    if (r != 1) return false; // Z_STREAM_END
    out.resize(st.total_out);
    return true;
}

// ---- minimal ZIP reader ----

bool read_zip_entry(const std::string &path, const std::string &name, Bytes &result) {
    FILE *f = fopen(path.c_str(), "rb");
    if (!f) return false;

    auto cleanup = [&](bool ret) {
        fclose(f);
        return ret;
    };

    if (fseeko(f, 0, SEEK_END) != 0) return cleanup(false);
    off_t size = ftello(f);
    if (size < 22) return cleanup(false);

    size_t tail_len = static_cast<size_t>(std::min<off_t>(size, 66000));
    Bytes tail(tail_len);
    if (fseeko(f, size - static_cast<off_t>(tail_len), SEEK_SET) != 0) return cleanup(false);
    if (fread(tail.data(), 1, tail_len, f) != tail_len) return cleanup(false);

    // Locate End Of Central Directory record
    size_t eocd = SIZE_MAX;
    for (size_t i = tail_len - 22 + 1; i-- > 0;) {
        uint32_t sig;
        if (u32at(tail, i, sig) && sig == 0x06054b50) {
            eocd = i;
            break;
        }
    }
    if (eocd == SIZE_MAX) return cleanup(false);

    uint16_t count;
    uint32_t cd_size, cd_off;
    if (!u16at(tail, eocd + 10, count) || !u32at(tail, eocd + 12, cd_size) ||
        !u32at(tail, eocd + 16, cd_off))
        return cleanup(false);
    if (cd_size > 32u * 1024 * 1024) return cleanup(false);

    Bytes cd(cd_size);
    if (fseeko(f, cd_off, SEEK_SET) != 0) return cleanup(false);
    if (fread(cd.data(), 1, cd_size, f) != cd_size) return cleanup(false);

    size_t off = 0;
    for (uint16_t n = 0; n < count; n++) {
        uint32_t sig, comp, uncomp, local;
        uint16_t method, ename_len, extra_len, comment_len;
        if (!u32at(cd, off, sig) || sig != 0x02014b50) return cleanup(false);
        if (!u16at(cd, off + 10, method) || !u32at(cd, off + 20, comp) ||
            !u32at(cd, off + 24, uncomp) || !u16at(cd, off + 28, ename_len) ||
            !u16at(cd, off + 30, extra_len) || !u16at(cd, off + 32, comment_len) ||
            !u32at(cd, off + 42, local))
            return cleanup(false);
        if (off + 46 + ename_len > cd.size()) return cleanup(false);

        if (ename_len == name.size() && memcmp(&cd[off + 46], name.data(), ename_len) == 0) {
            if (comp > MAX_MANIFEST_BYTES || uncomp > MAX_MANIFEST_BYTES || uncomp == 0)
                return cleanup(false);

            Bytes lh(30);
            if (fseeko(f, local, SEEK_SET) != 0) return cleanup(false);
            if (fread(lh.data(), 1, 30, f) != 30) return cleanup(false);
            uint32_t lsig;
            uint16_t lh_name, lh_extra;
            if (!u32at(lh, 0, lsig) || lsig != 0x04034b50) return cleanup(false);
            if (!u16at(lh, 26, lh_name) || !u16at(lh, 28, lh_extra)) return cleanup(false);
            if (fseeko(f, static_cast<off_t>(local) + 30 + lh_name + lh_extra, SEEK_SET) != 0)
                return cleanup(false);

            if (method == 0) {
                result.assign(uncomp, 0);
                return cleanup(fread(result.data(), 1, uncomp, f) == uncomp);
            }
            if (method == 8) {
                Bytes raw(comp);
                if (fread(raw.data(), 1, comp, f) != comp) return cleanup(false);
                return cleanup(inflate_raw(raw, uncomp, result));
            }
            return cleanup(false);
        }
        off += 46 + ename_len + extra_len + comment_len;
    }
    return cleanup(false);
}

// ---- binary AndroidManifest.xml (AXML) parser ----

struct StringPool {
    const Bytes *b = nullptr;
    size_t offs = 0;
    size_t start = 0;
    size_t count = 0;
    bool utf8 = false;

    bool init(const Bytes &buf, size_t off) {
        uint16_t type, hdr;
        uint32_t cnt, flags, str_start;
        if (!u16at(buf, off, type) || type != CHUNK_STRING_POOL) return false;
        if (!u16at(buf, off + 2, hdr) || !u32at(buf, off + 8, cnt) ||
            !u32at(buf, off + 16, flags) || !u32at(buf, off + 20, str_start))
            return false;
        if (cnt > (1u << 20) || off + hdr + static_cast<size_t>(cnt) * 4 > buf.size()) return false;
        b = &buf;
        offs = off + hdr;
        start = off + str_start;
        count = cnt;
        utf8 = (flags & 0x100) != 0;
        return true;
    }

    static bool len8(const Bytes &buf, size_t p, size_t &len, size_t &consumed) {
        if (p >= buf.size()) return false;
        uint8_t b0 = buf[p];
        if (b0 & 0x80) {
            if (p + 1 >= buf.size()) return false;
            len = (static_cast<size_t>(b0 & 0x7f) << 8) | buf[p + 1];
            consumed = 2;
        } else {
            len = b0;
            consumed = 1;
        }
        return true;
    }

    bool get(uint32_t i, std::string &out) const {
        if (!b || i >= count) return false;
        uint32_t rel;
        if (!u32at(*b, offs + static_cast<size_t>(i) * 4, rel)) return false;
        size_t p = start + rel;

        if (utf8) {
            size_t l1, n1, l2, n2;
            if (!len8(*b, p, l1, n1) || !len8(*b, p + n1, l2, n2)) return false;
            size_t s = p + n1 + n2;
            if (s + l2 > b->size()) return false;
            out.assign(reinterpret_cast<const char *>(&(*b)[s]), l2);
            return true;
        }

        // UTF-16: only ASCII-range strings matter for attribute/element names
        uint16_t v;
        if (!u16at(*b, p, v)) return false;
        size_t len, hdr;
        if (v & 0x8000) {
            uint16_t lo;
            if (!u16at(*b, p + 2, lo)) return false;
            len = (static_cast<size_t>(v & 0x7fff) << 16) | lo;
            hdr = 4;
        } else {
            len = v;
            hdr = 2;
        }
        if (len > (1u << 20)) return false;
        out.clear();
        out.reserve(len);
        for (size_t k = 0; k < len; k++) {
            uint16_t u;
            if (!u16at(*b, p + hdr + k * 2, u)) return false;
            out.push_back(u < 0x80 ? static_cast<char>(u) : '?');
        }
        return true;
    }

    bool equals(uint32_t i, const char *s) const {
        std::string tmp;
        return get(i, tmp) && tmp == s;
    }
};

// Returns: -1 = not <application>, 0 = application but not game, 1 = game
int check_application_attrs(const Bytes &xml, size_t off, size_t hdr, const StringPool &pool,
                            size_t resmap_off, size_t resmap_len) {
    size_t ext = off + hdr;
    uint32_t tag_name;
    if (!u32at(xml, ext + 4, tag_name) || !pool.equals(tag_name, "application")) return -1;

    uint16_t attr_start, attr_size, attr_count;
    if (!u16at(xml, ext + 8, attr_start) || !u16at(xml, ext + 10, attr_size) ||
        !u16at(xml, ext + 12, attr_count))
        return 0;
    if (attr_size < 20) return 0;

    size_t base = ext + attr_start;
    for (uint16_t k = 0; k < attr_count; k++) {
        size_t a = base + static_cast<size_t>(k) * attr_size;
        if (a + 20 > xml.size()) break;

        uint32_t ns, name, data;
        uint8_t dtype = xml[a + 15];
        if (!u32at(xml, a, ns) || !u32at(xml, a + 4, name) || !u32at(xml, a + 16, data)) return 0;

        uint32_t res_id = 0;
        bool has_res_id = false;
        if (static_cast<size_t>(name) * 4 + 4 <= resmap_len) {
            has_res_id = u32at(xml, resmap_off + static_cast<size_t>(name) * 4, res_id);
        }

        auto is_android_ns = [&]() {
            std::string s;
            return pool.get(ns, s) && s == ANDROID_NS;
        };

        bool is_app_category = (has_res_id && res_id == ANDROID_APP_CATEGORY_ATTR) ||
                               (pool.equals(name, "appCategory") && is_android_ns());
        if (is_app_category && (dtype == 0x10 || dtype == 0x11) && data == 0) return 1;

        bool is_game_attr = (has_res_id && res_id == ANDROID_IS_GAME_ATTR) ||
                            (pool.equals(name, "isGame") && is_android_ns());
        if (is_game_attr && dtype == 0x12 && data != 0) return 1;
    }
    return 0;
}

bool axml_is_game(const Bytes &xml) {
    uint16_t type, first_hdr;
    if (!u16at(xml, 0, type) || type != CHUNK_XML) return false;
    if (!u16at(xml, 2, first_hdr)) return false;

    size_t off = first_hdr;
    StringPool pool;
    bool have_pool = false;
    size_t resmap_off = 0, resmap_len = 0;

    while (off + 8 <= xml.size()) {
        uint16_t ty, hdr;
        uint32_t size;
        if (!u16at(xml, off, ty) || !u16at(xml, off + 2, hdr) || !u32at(xml, off + 4, size)) break;
        if (size < 8 || off + size > xml.size()) break;

        if (ty == CHUNK_STRING_POOL && !have_pool) {
            have_pool = pool.init(xml, off);
        } else if (ty == CHUNK_XML_RESOURCE_MAP && hdr <= size) {
            resmap_off = off + hdr;
            resmap_len = size - hdr;
        } else if (ty == CHUNK_XML_START_ELEMENT && have_pool) {
            int r = check_application_attrs(xml, off, hdr, pool, resmap_off, resmap_len);
            if (r >= 0) return r == 1;
        }
        off += size;
    }
    return false;
}

// ---- package discovery under /data/app ----

bool dir_pkg(const std::string &dirname, std::string &pkg) {
    size_t dash = dirname.find('-');
    if (dash == std::string::npos || dash == 0) return false;
    pkg = dirname.substr(0, dash);
    return pkg.find('.') != std::string::npos;
}

// Scans /data/app/~~<hash>==/<pkg>-<hash>==/base.apk and legacy /data/app/<pkg>-<n>/base.apk
void scan_app_root(const std::string &root, std::vector<std::pair<std::string, std::string>> &out) {
    std::error_code ec;
    for (const auto &entry: fs::directory_iterator(root, ec)) {
        std::error_code ec2;
        if (!entry.is_directory(ec2)) continue;

        std::string pkg;
        if (dir_pkg(entry.path().filename().string(), pkg)) {
            fs::path apk = entry.path() / "base.apk";
            if (fs::is_regular_file(apk, ec2)) {
                out.emplace_back(std::move(pkg), apk.string());
                continue;
            }
        }

        for (const auto &inner: fs::directory_iterator(entry.path(), ec2)) {
            std::error_code ec3;
            if (!inner.is_directory(ec3)) continue;
            std::string ipkg;
            if (!dir_pkg(inner.path().filename().string(), ipkg)) continue;
            fs::path apk = inner.path() / "base.apk";
            if (fs::is_regular_file(apk, ec3)) {
                out.emplace_back(std::move(ipkg), apk.string());
            }
        }
    }
}

bool apk_is_game(const std::string &apk_path) {
    Bytes manifest;
    if (!read_zip_entry(apk_path, "AndroidManifest.xml", manifest)) return false;
    return axml_is_game(manifest);
}

} // namespace

bool GameRegistry::populate_from_installed(const std::string &gamelist) {
    std::vector<std::pair<std::string, std::string>> apps;
    scan_app_root("/data/app", apps);

    std::vector<EncoreGameList> game_list;
    for (const auto &[pkg, apk]: apps) {
        if (!apk_is_game(apk)) continue;

        EncoreGameList game;
        game.package_name = pkg;
        game.lite_mode = false;
        game.enable_dnd = false;
        game_list.push_back(std::move(game));
    }

    std::sort(game_list.begin(), game_list.end(),
              [](const EncoreGameList &a, const EncoreGameList &b) { return a.package_name < b.package_name; });
    game_list.erase(std::unique(game_list.begin(), game_list.end(),
                                [](const EncoreGameList &a, const EncoreGameList &b) {
                                    return a.package_name == b.package_name;
                                }),
                    game_list.end());

    rapidjson::Document doc;
    doc.SetObject();
    rapidjson::Document::AllocatorType &allocator = doc.GetAllocator();

    for (const auto &game: game_list) {
        rapidjson::Value game_obj(rapidjson::kObjectType);
        game_obj.AddMember("lite_mode", game.lite_mode, allocator);
        game_obj.AddMember("enable_dnd", game.enable_dnd, allocator);

        rapidjson::Value key(game.package_name.c_str(), allocator);
        doc.AddMember(key, game_obj, allocator);
    }

    rapidjson::StringBuffer buffer;
    rapidjson::PrettyWriter<rapidjson::StringBuffer> writer(buffer);
    writer.SetIndent(' ', 2);
    doc.Accept(writer);

    std::ofstream output_file(gamelist);
    if (!output_file.is_open()) {
        LOGE_TAG("GameRegistry", "Failed to create gamelist: {}", gamelist);
        return false;
    }

    output_file << buffer.GetString();
    output_file.close();

    LOGI_TAG("GameRegistry", "Populated gamelist JSON with {} games", game_list.size());
    return true;
}

void GameRegistry::update_gamelist(const std::vector <EncoreGameList> &new_list) {
    std::lock_guard <std::mutex> lock(mutex_);

    game_packages_.clear();
    game_packages_.reserve(new_list.size());

    for (const auto &game: new_list) {
        if (validate_game_entry(game)) {
            game_packages_.push_back(game);
        }
    }

    std::sort(game_packages_.begin(), game_packages_.end(),
              [](const EncoreGameList &a, const EncoreGameList &b) {
                  return a.package_name < b.package_name;
              });

    LOGI_TAG("GameRegistry", "Updated registry with {} games", game_packages_.size());
}

const EncoreGameList *GameRegistry::find_game_ptr(const std::string &package_name) const {
    std::lock_guard <std::mutex> lock(mutex_);

    auto it = std::lower_bound(game_packages_.begin(), game_packages_.end(), package_name,
                               [](const EncoreGameList &game, const std::string &name) {
                                   return game.package_name < name;
                               });

    if (it != game_packages_.end() && it->package_name == package_name) {
        return &(*it);
    }

    return nullptr;
}

std::optional <EncoreGameList> GameRegistry::find_game(const std::string &package_name) const {
    const EncoreGameList *game = find_game_ptr(package_name);
    return game ? std::make_optional(*game) : std::nullopt;
}

bool GameRegistry::is_game_registered(const std::string &package_name) const {
    return find_game_ptr(package_name) != nullptr;
}

size_t GameRegistry::size() const {
    std::lock_guard <std::mutex> lock(mutex_);
    return game_packages_.size();
}

std::vector <std::string> GameRegistry::get_all_package_names() const {
    std::lock_guard <std::mutex> lock(mutex_);
    std::vector <std::string> packages;
    packages.reserve(game_packages_.size());

    for (const auto &game: game_packages_) {
        packages.push_back(game.package_name);
    }

    return packages;
}

bool GameRegistry::validate_game_entry(const EncoreGameList &game) const {
    if (game.package_name.empty()) {
        LOGW_TAG("GameRegistry", "Skipping game with empty package name");
        return false;
    }

    return true;
}
