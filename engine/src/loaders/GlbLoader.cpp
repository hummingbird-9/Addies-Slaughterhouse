#include "GlbLoader.hpp"
#include "../core/Json.hpp"
#include "PngDecoder.hpp"
#include "../renderer/WebGL3DRenderer.hpp"
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <unordered_map>

namespace hb {

int Model::FindNode(const char* name) const {
    for (size_t i = 0; i < nodes.size(); ++i)
        if (nodes[i].name == name) return (int)i;
    return -1;
}

ModelNode* Model::Node(const char* name) {
    int i = FindNode(name);
    return i >= 0 ? &nodes[(size_t)i] : nullptr;
}

const ModelNode* Model::Node(const char* name) const {
    int i = FindNode(name);
    return i >= 0 ? &nodes[(size_t)i] : nullptr;
}

void Model::UpdateWorld() {
    std::vector<char> done(nodes.size(), 0);
    std::function<void(int)> visit = [&](int index) {
        if (index < 0 || index >= (int)nodes.size() || done[(size_t)index]) return;
        ModelNode& n = nodes[(size_t)index];
        n.local = ComposeTRS(n.translation, n.rotation, n.scale);
        if (n.parent >= 0) {
            visit(n.parent);
            n.world = nodes[(size_t)n.parent].world * n.local;
        } else {
            n.world = n.local;
        }
        done[(size_t)index] = 1;
    };
    for (int i = 0; i < (int)nodes.size(); ++i) visit(i);
}

void Model::ResetToRest() {
    for (ModelNode& n : nodes) {
        n.translation = n.restTranslation;
        n.rotation = n.restRotation;
        n.scale = n.restScale;
        n.visible = true;
    }
    UpdateWorld();
}

Quat QuatMul(const Quat& a, const Quat& b) {
    Quat out;
    out.x = a.w * b.x + b.w * a.x + a.y * b.z - a.z * b.y;
    out.y = a.w * b.y + b.w * a.y + a.z * b.x - a.x * b.z;
    out.z = a.w * b.z + b.w * a.z + a.x * b.y - a.y * b.x;
    out.w = a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z;
    return out;
}

Quat QuatNormalize(const Quat& q) {
    float len = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z + q.w * q.w);
    if (len < 1e-8f) return Quat(0.0f, 0.0f, 0.0f, 1.0f);
    return Quat(q.x / len, q.y / len, q.z / len, q.w / len);
}

Quat QuatFromEuler(float x, float y, float z) {
    // q = yaw(Y) * pitch(X) * roll(Z)
    float cx = std::cos(x * 0.5f), sx = std::sin(x * 0.5f);
    float cy = std::cos(y * 0.5f), sy = std::sin(y * 0.5f);
    float cz = std::cos(z * 0.5f), sz = std::sin(z * 0.5f);
    Quat qx(sx, 0.0f, 0.0f, cx), qy(0.0f, sy, 0.0f, cy), qz(0.0f, 0.0f, sz, cz);
    return QuatNormalize(QuatMul(qy, QuatMul(qx, qz)));
}

Vec3 QuatRotate(const Quat& q, const Vec3& v) {
    Quat qv(v.x, v.y, v.z, 0.0f);
    Quat conj(-q.x, -q.y, -q.z, q.w);
    Quat r = QuatMul(QuatMul(q, qv), conj);
    return Vec3(r.x, r.y, r.z);
}

Quat QuatSlerp(const Quat& a, const Quat& b, float t) {
    Quat bb = b;
    float dot = a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
    if (dot < 0.0f) {
        dot = -dot;
        bb.x = -bb.x;
        bb.y = -bb.y;
        bb.z = -bb.z;
        bb.w = -bb.w;
    }
    if (dot > 0.9995f) {
        return QuatNormalize(Quat(Lerp(a.x, bb.x, t), Lerp(a.y, bb.y, t), Lerp(a.z, bb.z, t), Lerp(a.w, bb.w, t)));
    }
    float theta = std::acos(Clampf(dot, -1.0f, 1.0f));
    float sinTheta = std::sin(theta);
    float wa = std::sin((1.0f - t) * theta) / sinTheta;
    float wb = std::sin(t * theta) / sinTheta;
    return QuatNormalize(Quat(a.x * wa + bb.x * wb, a.y * wa + bb.y * wb, a.z * wa + bb.z * wb,
                              a.w * wa + bb.w * wb));
}

Mat4 ComposeTRS(const Vec3& t, const Quat& q, const Vec3& s) {
    Mat4 m;
    float x = q.x, y = q.y, z = q.z, w = q.w;
    float xx = x * x, yy = y * y, zz = z * z;
    float xy = x * y, xz = x * z, yz = y * z;
    float wx = w * x, wy = w * y, wz = w * z;
    m.m[0] = (1.0f - 2.0f * (yy + zz)) * s.x;
    m.m[1] = (2.0f * (xy + wz)) * s.x;
    m.m[2] = (2.0f * (xz - wy)) * s.x;
    m.m[3] = 0.0f;
    m.m[4] = (2.0f * (xy - wz)) * s.y;
    m.m[5] = (1.0f - 2.0f * (xx + zz)) * s.y;
    m.m[6] = (2.0f * (yz + wx)) * s.y;
    m.m[7] = 0.0f;
    m.m[8] = (2.0f * (xz + wy)) * s.z;
    m.m[9] = (2.0f * (yz - wx)) * s.z;
    m.m[10] = (1.0f - 2.0f * (xx + yy)) * s.z;
    m.m[11] = 0.0f;
    m.m[12] = t.x;
    m.m[13] = t.y;
    m.m[14] = t.z;
    m.m[15] = 1.0f;
    return m;
}

namespace {

struct Span {
    const uint8_t* data = nullptr;
    size_t size = 0;
};

int ComponentCount(const std::string& type) {
    if (type == "SCALAR") return 1;
    if (type == "VEC2") return 2;
    if (type == "VEC3") return 3;
    if (type == "VEC4") return 4;
    if (type == "MAT4") return 16;
    return 0;
}

int ComponentSize(int componentType) {
    switch (componentType) {
        case 5120: case 5121: return 1;
        case 5122: case 5123: return 2;
        case 5125: case 5126: return 4;
        default: return 0;
    }
}

uint32_t ReadLE(const uint8_t* p, int bytes) {
    uint32_t v = 0;
    for (int i = 0; i < bytes; ++i) v |= (uint32_t)p[i] << (8 * i);
    return v;
}

float ReadComponent(const uint8_t* p, int componentType, bool normalized) {
    switch (componentType) {
        case 5126: { float f; std::memcpy(&f, p, 4); return f; }
        case 5121: return normalized ? (float)p[0] / 255.0f : (float)p[0];
        case 5120: return normalized ? std::max((float)(int8_t)p[0] / 127.0f, -1.0f) : (float)(int8_t)p[0];
        case 5123: return normalized ? (float)ReadLE(p, 2) / 65535.0f : (float)ReadLE(p, 2);
        case 5122: return (float)(int16_t)ReadLE(p, 2);
        case 5125: return (float)ReadLE(p, 4);
        default: return 0.0f;
    }
}

struct GltfReader {
    Json::Value root;
    Span bin;
    WebGL3DRenderer* renderer = nullptr;
    std::vector<Material> materials;
    std::vector<const Texture*> textures;
    std::string error;

    const Json::Value* Array(const char* key) const {
        const Json::Value* v = root.Find(key);
        return (v && v->IsArray()) ? v : nullptr;
    }

    const Json::Value* Accessor(int index) const {
        const Json::Value* arr = Array("accessors");
        if (!arr || index < 0 || index >= (int)arr->Size()) return nullptr;
        return &arr->At((size_t)index);
    }

    bool AccessorLayout(int index, const Json::Value*& acc, const Json::Value*& view, size_t& base, int& comps,
                        int& compType, size_t& stride, int& count) const {
        acc = Accessor(index);
        const Json::Value* views = Array("bufferViews");
        if (!acc || !views) return false;
        int viewIndex = acc->IntAt("bufferView", -1);
        if (viewIndex < 0 || viewIndex >= (int)views->Size()) return false;
        view = &views->At((size_t)viewIndex);
        comps = ComponentCount(acc->StrAt("type", ""));
        compType = acc->IntAt("componentType", 0);
        count = acc->IntAt("count", 0);
        int compSize = ComponentSize(compType);
        if (comps <= 0 || compSize <= 0 || count <= 0) return false;
        size_t viewOffset = (size_t)view->IntAt("byteOffset", 0);
        size_t accOffset = (size_t)acc->IntAt("byteOffset", 0);
        size_t viewLen = (size_t)view->IntAt("byteLength", 0);
        base = viewOffset + accOffset;
        stride = (size_t)view->IntAt("byteStride", 0);
        if (stride == 0) stride = (size_t)(comps * compSize);
        size_t needed = (size_t)(count - 1) * stride + (size_t)(comps * compSize);
        if (base > bin.size || base + needed > bin.size || viewOffset + viewLen > bin.size) return false;
        return true;
    }

    bool ReadFloats(int accessorIndex, std::vector<float>& out, int& compsOut) const {
        const Json::Value* acc = nullptr;
        const Json::Value* view = nullptr;
        size_t base = 0, stride = 0;
        int comps = 0, compType = 0, count = 0;
        if (!AccessorLayout(accessorIndex, acc, view, base, comps, compType, stride, count)) return false;
        bool normalized = acc->BoolAt("normalized", false);
        int compSize = ComponentSize(compType);
        out.resize((size_t)count * (size_t)comps);
        for (int i = 0; i < count; ++i) {
            const uint8_t* item = bin.data + base + (size_t)i * stride;
            for (int c = 0; c < comps; ++c) {
                out[(size_t)i * (size_t)comps + (size_t)c] = ReadComponent(item + c * compSize, compType, normalized);
            }
        }
        compsOut = comps;
        return true;
    }

    bool ReadIndices(int accessorIndex, std::vector<uint32_t>& out) const {
        const Json::Value* acc = nullptr;
        const Json::Value* view = nullptr;
        size_t base = 0, stride = 0;
        int comps = 0, compType = 0, count = 0;
        if (!AccessorLayout(accessorIndex, acc, view, base, comps, compType, stride, count)) return false;
        int compSize = ComponentSize(compType);
        out.resize((size_t)count);
        for (int i = 0; i < count; ++i) {
            out[(size_t)i] = ReadLE(bin.data + base + (size_t)i * stride, compSize);
        }
        return true;
    }

    const Texture* LoadTexture(int textureIndex) {
        const Json::Value* texs = Array("textures");
        const Json::Value* images = Array("images");
        const Json::Value* views = Array("bufferViews");
        if (!texs || !images || !views) return nullptr;
        if (textureIndex < 0 || textureIndex >= (int)texs->Size()) return nullptr;
        if ((int)textures.size() <= textureIndex) textures.resize((size_t)textureIndex + 1, nullptr);
        if (textures[(size_t)textureIndex]) return textures[(size_t)textureIndex];
        int imageIndex = texs->At((size_t)textureIndex).IntAt("source", -1);
        if (imageIndex < 0 || imageIndex >= (int)images->Size()) return nullptr;
        const Json::Value& img = images->At((size_t)imageIndex);
        int viewIndex = img.IntAt("bufferView", -1);
        if (viewIndex < 0 || viewIndex >= (int)views->Size()) return nullptr;
        const Json::Value& bv = views->At((size_t)viewIndex);
        size_t off = (size_t)bv.IntAt("byteOffset", 0);
        size_t len = (size_t)bv.IntAt("byteLength", 0);
        if (off + len > bin.size) return nullptr;
        std::vector<uint8_t> rgba;
        int w = 0, h = 0;
        std::string err;
        if (!PngDecoder::DecodeRGBA(bin.data + off, len, rgba, w, h, &err)) {
            printf("[hb][glb] embedded texture decode failed: %s\n", err.c_str());
            return nullptr;
        }
        const Texture* t = renderer->CreateTextureRGBA(w, h, rgba.data(), true, true, true, true);
        textures[(size_t)textureIndex] = t;
        return t;
    }

    Material LoadMaterial(int index) {
        Material m;
        m.useVertexColors = true;
        m.roughness = 0.82f;
        m.metallic = 0.0f;
        const Json::Value* arr = Array("materials");
        if (!arr || index < 0 || index >= (int)arr->Size()) return m;
        const Json::Value& def = arr->At((size_t)index);
        const Json::Value* pbr = def.Find("pbrMetallicRoughness");
        if (pbr) {
            const Json::Value* base = pbr->Find("baseColorFactor");
            if (base && base->IsArray() && base->Size() >= 3) {
                m.baseColor = Vec3(base->At(0).Float(1.0f), base->At(1).Float(1.0f), base->At(2).Float(1.0f));
                if (base->Size() >= 4) m.alpha = base->At(3).Float(1.0f);
            }
            const Json::Value* bct = pbr->Find("baseColorTexture");
            if (bct) m.albedo = LoadTexture(bct->IntAt("index", -1));
            m.metallic = pbr->FloatAt("metallicFactor", 0.0f);
            m.roughness = pbr->FloatAt("roughnessFactor", 0.82f);
        }
        const Json::Value* em = def.Find("emissiveFactor");
        if (em && em->IsArray() && em->Size() >= 3) {
            m.emissiveColor = Vec3(em->At(0).Float(0.0f), em->At(1).Float(0.0f), em->At(2).Float(0.0f));
            m.emissiveStrength = def.FloatAt("emissiveStrength", 1.0f);
            if (def.Find("extensions")) {
                const Json::Value* ext = def.Find("extensions");
                const Json::Value* e1 = ext ? ext->Find("KHR_materials_emissive_strength") : nullptr;
                if (e1) m.emissiveStrength = e1->FloatAt("emissiveStrength", m.emissiveStrength);
            }
        }
        m.doubleSided = def.BoolAt("doubleSided", false);
        m.transparent = m.alpha < 0.999f;
        return m;
    }
};

bool ReadFile(const char* path, std::vector<uint8_t>& out) {
    FILE* f = std::fopen(path, "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END);
    long len = std::ftell(f);
    std::fseek(f, 0, SEEK_SET);
    if (len <= 0) {
        std::fclose(f);
        return false;
    }
    out.resize((size_t)len);
    size_t got = std::fread(out.data(), 1, (size_t)len, f);
    std::fclose(f);
    return got == (size_t)len;
}

} // namespace

bool GlbLoader::LoadFile(WebGL3DRenderer& renderer, const char* path, Model& out, std::string* error) {
    std::vector<uint8_t> bytes;
    if (!ReadFile(path, bytes)) {
        if (error) *error = std::string("cannot open ") + path;
        return false;
    }
    return LoadMemory(renderer, bytes.data(), bytes.size(), out, error);
}

bool GlbLoader::LoadMemory(WebGL3DRenderer& renderer, const uint8_t* data, size_t size, Model& out, std::string* error) {
    auto fail = [&](const std::string& msg) {
        if (error) *error = msg;
        printf("[hb][glb] %s\n", msg.c_str());
        return false;
    };
    if (!data || size < 20) return fail("file too small");
    if (ReadLE(data, 4) != 0x46546C67u) return fail("bad magic (not a GLB)");
    uint32_t total = ReadLE(data + 8, 4);
    if (total > size) return fail("length mismatch");
    size_t pos = 12;
    GltfReader reader;
    reader.renderer = &renderer;
    bool haveJson = false, haveBin = false;
    while (pos + 8 <= total) {
        uint32_t chunkLen = ReadLE(data + pos, 4);
        uint32_t chunkType = ReadLE(data + pos + 4, 4);
        pos += 8;
        if (pos + chunkLen > total) break;
        if (chunkType == 0x4E4F534Au) {
            if (!Json::Parse((const char*)(data + pos), chunkLen, reader.root)) return fail("JSON chunk parse error");
            haveJson = true;
        } else if (chunkType == 0x004E4942u) {
            reader.bin.data = data + pos;
            reader.bin.size = chunkLen;
            haveBin = true;
        }
        pos += chunkLen;
    }
    if (!haveJson) return fail("missing JSON chunk");

    out = Model();

    const Json::Value* mats = reader.Array("materials");
    if (mats) {
        reader.materials.reserve(mats->Size());
        for (size_t i = 0; i < mats->Size(); ++i) reader.materials.push_back(reader.LoadMaterial((int)i));
    }

    std::vector<std::vector<int>> meshPrimitives;
    const Json::Value* meshes = reader.Array("meshes");
    if (meshes) {
        meshPrimitives.resize(meshes->Size());
        for (size_t mi = 0; mi < meshes->Size(); ++mi) {
            const Json::Value& meshDef = meshes->At(mi);
            const Json::Value* prims = meshDef.Find("primitives");
            if (!prims || !prims->IsArray()) continue;
            for (size_t pi = 0; pi < prims->Size(); ++pi) {
                const Json::Value& prim = prims->At(pi);
                const Json::Value* attrs = prim.Find("attributes");
                if (!attrs) continue;
                int posAcc = attrs->IntAt("POSITION", -1);
                if (posAcc < 0) continue;
                std::vector<float> positions;
                int comps = 0;
                if (!reader.ReadFloats(posAcc, positions, comps) || comps < 3) continue;
                int vertexCount = (int)(positions.size() / 3);
                std::vector<float> normals;
                int normalComps = 0;
                int normalAcc = attrs->IntAt("NORMAL", -1);
                if (normalAcc >= 0) reader.ReadFloats(normalAcc, normals, normalComps);
                std::vector<float> uvs;
                int uvComps = 0;
                int uvAcc = attrs->IntAt("TEXCOORD_0", -1);
                if (uvAcc >= 0) reader.ReadFloats(uvAcc, uvs, uvComps);
                std::vector<float> colors;
                int colorComps = 0;
                int colorAcc = attrs->IntAt("COLOR_0", -1);
                if (colorAcc >= 0) reader.ReadFloats(colorAcc, colors, colorComps);

                std::vector<uint32_t> indices;
                int idxAcc = prim.IntAt("indices", -1);
                if (idxAcc >= 0) {
                    if (!reader.ReadIndices(idxAcc, indices)) continue;
                } else {
                    indices.resize((size_t)vertexCount);
                    for (int i = 0; i < vertexCount; ++i) indices[(size_t)i] = (uint32_t)i;
                }

                std::vector<Vertex> verts((size_t)vertexCount);
                for (int v = 0; v < vertexCount; ++v) {
                    Vertex& vv = verts[(size_t)v];
                    vv.position = Vec3(positions[(size_t)v * 3], positions[(size_t)v * 3 + 1], positions[(size_t)v * 3 + 2]);
                    if (normalComps >= 3 && (size_t)(v + 1) * 3 <= normals.size()) {
                        vv.normal = Vec3(normals[(size_t)v * 3], normals[(size_t)v * 3 + 1], normals[(size_t)v * 3 + 2]).Normalized();
                    } else {
                        vv.normal = Vec3(0.0f, 1.0f, 0.0f);
                    }
                    if (uvComps >= 2 && (size_t)(v + 1) * 2 <= uvs.size()) {
                        vv.uv = Vec2(uvs[(size_t)v * 2], uvs[(size_t)v * 2 + 1]);
                    }
                    if (colorComps >= 3 && (size_t)(v + 1) * (size_t)colorComps <= colors.size()) {
                        vv.color = Vec3(colors[(size_t)v * colorComps], colors[(size_t)v * colorComps + 1],
                                        colors[(size_t)v * colorComps + 2]);
                    }
                }

                ModelPrimitive mp;
                int matIndex = prim.IntAt("material", -1);
                if (matIndex >= 0 && matIndex < (int)reader.materials.size()) {
                    mp.material = reader.materials[(size_t)matIndex];
                } else {
                    mp.material.useVertexColors = colorComps >= 3;
                    mp.material.roughness = 0.82f;
                }
                if (colorComps < 3) mp.material.useVertexColors = false;
                mp.mesh.Upload(verts, indices);
                if (!mp.mesh.Valid()) continue;
                out.primitives.push_back(std::move(mp));
                meshPrimitives[mi].push_back((int)out.primitives.size() - 1);
            }
        }
    }

    const Json::Value* nodes = reader.Array("nodes");
    if (nodes) {
        out.nodes.resize(nodes->Size());
        for (size_t i = 0; i < nodes->Size(); ++i) {
            const Json::Value& def = nodes->At(i);
            ModelNode& n = out.nodes[i];
            n.name = def.StrAt("name", "");
            const Json::Value* t = def.Find("translation");
            if (t && t->IsArray() && t->Size() >= 3)
                n.translation = n.restTranslation = Vec3(t->At(0).Float(), t->At(1).Float(), t->At(2).Float());
            const Json::Value* r = def.Find("rotation");
            if (r && r->IsArray() && r->Size() >= 4)
                n.rotation = n.restRotation = QuatNormalize(
                    Quat(r->At(0).Float(), r->At(1).Float(), r->At(2).Float(), r->At(3).Float()));
            const Json::Value* s = def.Find("scale");
            if (s && s->IsArray() && s->Size() >= 3)
                n.scale = n.restScale = Vec3(s->At(0).Float(1.0f), s->At(1).Float(1.0f), s->At(2).Float(1.0f));
            const Json::Value* m = def.Find("matrix");
            if (m && m->IsArray() && m->Size() >= 16) {
                float mm[16];
                for (int k = 0; k < 16; ++k) mm[k] = m->At((size_t)k).Float(k % 5 == 0 ? 1.0f : 0.0f);
                n.restTranslation = Vec3(mm[12], mm[13], mm[14]);
                Vec3 c0(mm[0], mm[1], mm[2]), c1(mm[4], mm[5], mm[6]), c2(mm[8], mm[9], mm[10]);
                n.restScale = Vec3(c0.Length(), c1.Length(), c2.Length());
                if (n.restScale.x > 1e-6f) c0 = c0 / n.restScale.x;
                if (n.restScale.y > 1e-6f) c1 = c1 / n.restScale.y;
                if (n.restScale.z > 1e-6f) c2 = c2 / n.restScale.z;
                float trace = c0.x + c1.y + c2.z;
                Quat q;
                if (trace > 0.0f) {
                    float k = std::sqrt(trace + 1.0f) * 2.0f;
                    q = Quat((c1.z - c2.y) / k, (c2.x - c0.z) / k, (c0.y - c1.x) / k, 0.25f * k);
                } else if (c0.x > c1.y && c0.x > c2.z) {
                    float k = std::sqrt(1.0f + c0.x - c1.y - c2.z) * 2.0f;
                    q = Quat(0.25f * k, (c1.x + c0.y) / k, (c2.x + c0.z) / k, (c1.z - c2.y) / k);
                } else if (c1.y > c2.z) {
                    float k = std::sqrt(1.0f + c1.y - c0.x - c2.z) * 2.0f;
                    q = Quat((c1.x + c0.y) / k, 0.25f * k, (c2.y + c1.z) / k, (c2.x - c0.z) / k);
                } else {
                    float k = std::sqrt(1.0f + c2.z - c0.x - c1.y) * 2.0f;
                    q = Quat((c2.x + c0.z) / k, (c2.y + c1.z) / k, 0.25f * k, (c0.y - c1.x) / k);
                }
                n.restRotation = QuatNormalize(q);
                n.translation = n.restTranslation;
                n.rotation = n.restRotation;
                n.scale = n.restScale;
            }
            int meshIndex = def.IntAt("mesh", -1);
            if (meshIndex >= 0 && meshIndex < (int)meshPrimitives.size()) {
                n.primitives = meshPrimitives[(size_t)meshIndex];
            }
        }
        for (size_t i = 0; i < nodes->Size(); ++i) {
            const Json::Value* children = nodes->At(i).Find("children");
            if (!children || !children->IsArray()) continue;
            for (size_t c = 0; c < children->Size(); ++c) {
                int ci = children->At(c).Int(-1);
                if (ci >= 0 && ci < (int)out.nodes.size()) out.nodes[(size_t)ci].parent = (int)i;
            }
        }
    }

    const Json::Value* animations = reader.Array("animations");
    if (animations) {
        for (size_t ai = 0; ai < animations->Size(); ++ai) {
            const Json::Value& def = animations->At(ai);
            const Json::Value* channels = def.Find("channels");
            const Json::Value* samplers = def.Find("samplers");
            if (!channels || !samplers) continue;
            AnimClip clip;
            clip.name = def.StrAt("name", "");
            for (size_t ci = 0; ci < channels->Size(); ++ci) {
                const Json::Value& ch = channels->At(ci);
                const Json::Value* target = ch.Find("target");
                if (!target) continue;
                int nodeIndex = target->IntAt("node", -1);
                std::string path = target->StrAt("path", "");
                int samplerIndex = ch.IntAt("sampler", -1);
                if (nodeIndex < 0 || nodeIndex >= (int)out.nodes.size() || samplerIndex < 0 ||
                    samplerIndex >= (int)samplers->Size())
                    continue;
                const Json::Value& smp = samplers->At((size_t)samplerIndex);
                AnimTrack track;
                track.node = nodeIndex;
                if (path == "translation") track.path = 0;
                else if (path == "rotation") track.path = 1;
                else if (path == "scale") track.path = 2;
                else continue;
                std::string interp = smp.StrAt("interpolation", "LINEAR");
                track.interpolation = interp == "STEP" ? 1 : 0;
                int timeComps = 0, valueComps = 0;
                if (!reader.ReadFloats(smp.IntAt("input", -1), track.times, timeComps)) continue;
                if (!reader.ReadFloats(smp.IntAt("output", -1), track.values, valueComps)) continue;
                if (track.times.empty() || track.values.empty()) continue;
                int expected = track.path == 1 ? 4 : 3;
                if (valueComps != expected) continue;
                clip.duration = std::max(clip.duration, track.times.back());
                clip.tracks.push_back(std::move(track));
            }
            if (!clip.tracks.empty()) out.clips.push_back(std::move(clip));
        }
    }

    if (out.nodes.empty()) return fail("no nodes");
    (void)haveBin;
    out.ResetToRest();
    return true;
}

void SubmitModel(WebGL3DRenderer& renderer, const Model& model, const Mat4& root, bool castShadow, bool receiveShadow) {
    for (const ModelNode& n : model.nodes) {
        if (!n.visible || n.primitives.empty()) continue;
        Mat4 world = root * n.world;
        for (int pi : n.primitives) {
            if (pi < 0 || pi >= (int)model.primitives.size()) continue;
            const ModelPrimitive& p = model.primitives[(size_t)pi];
            if (!p.mesh.Valid()) continue;
            renderer.Submit(p.mesh, p.material, world, castShadow, receiveShadow);
        }
    }
}

} // namespace hb
