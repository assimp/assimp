/*
Open Asset Import Library (assimp)
----------------------------------------------------------------------
Typed BLEND animation emit (Object TRS, pose, morph). MeshCache MDD is Host-only.
----------------------------------------------------------------------
*/

#ifndef ASSIMP_BUILD_NO_BLEND_IMPORTER

#include "BlenderAnimEmit.h"
#include <assimp/CreateAnimMesh.h>
#include <algorithm>
#include <array>
#include <assimp/IOSystem.hpp>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>

using namespace Assimp;
using namespace Assimp::Blender;

namespace {

float BlendEvalFCurve(const FCurve &fc, float time) {
    if (fc.bezt.empty()) {
        return 0.f;
    }
    if (time <= fc.bezt.front().vec[1][0]) {
        return fc.bezt.front().vec[1][1];
    }
    if (time >= fc.bezt.back().vec[1][0]) {
        return fc.bezt.back().vec[1][1];
    }
    for (size_t i = 1; i < fc.bezt.size(); ++i) {
        const float t0 = fc.bezt[i - 1].vec[1][0];
        const float t1 = fc.bezt[i].vec[1][0];
        if (time <= t1) {
            const float v0 = fc.bezt[i - 1].vec[1][1];
            const float v1 = fc.bezt[i].vec[1][1];
            const float u = (t1 > t0) ? ((time - t0) / (t1 - t0)) : 0.f;
            return v0 + (v1 - v0) * u;
        }
    }
    return fc.bezt.back().vec[1][1];
}

const FCurve *BlendCastFCurve(const ElemBase *e) {
    if (e == nullptr) {
        return nullptr;
    }
    if (e->dna_type != nullptr && !BlendCStrEq(e->dna_type, "FCurve")) {
        return nullptr;
    }
    return static_cast<const FCurve *>(e);
}

void BlendCollectActionFCurves(const bAction &act, std::vector<const FCurve *> &out) {
    BlendPtrVisit curves;
    for (std::shared_ptr<ElemBase> cur = act.curves.first; cur && curves.enter(cur.get());) {
        const FCurve *fc = BlendCastFCurve(cur.get());
        if (fc == nullptr) {
            break;
        }
        out.push_back(fc);
        cur = fc->next;
    }
    for (const std::shared_ptr<ActionStripKeyframeData> &strip : act.strip_keyframe_data_array) {
        if (!strip) {
            continue;
        }
        for (const std::shared_ptr<ActionChannelBag> &bag : strip->channelbag_array) {
            if (!bag) {
                continue;
            }
            for (const std::shared_ptr<FCurve> &fc : bag->fcurve_array) {
                if (fc) {
                    out.push_back(fc.get());
                }
            }
        }
    }
}

aiAnimBehaviour BlendExtendToBehaviour(short extend) {
    if (extend == FCurve::Extend_Linear) {
        return aiAnimBehaviour_LINEAR;
    }
    if (extend == FCurve::Extend_Constant) {
        return aiAnimBehaviour_CONSTANT;
    }
    return aiAnimBehaviour_DEFAULT;
}

aiAnimBehaviour BlendMergeExtend(aiAnimBehaviour a, short extend) {
    const aiAnimBehaviour b = BlendExtendToBehaviour(extend);
    if (a == aiAnimBehaviour_DEFAULT) {
        return b;
    }
    if (b == aiAnimBehaviour_DEFAULT) {
        return a;
    }
    return (a == b) ? a : aiAnimBehaviour_DEFAULT;
}

template <typename M4>
void BlendIdentityM4(M4 &m) {
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            m[i][j] = (i == j) ? 1.f : 0.f;
        }
    }
}

template <typename M3, typename Q>
void BlendQuatToMat3(M3 &m, const Q &q) {
    const float w = q[0];
    const float x = q[1];
    const float y = q[2];
    const float z = q[3];
    const float xx = x * x;
    const float yy = y * y;
    const float zz = z * z;
    const float xy = x * y;
    const float xz = x * z;
    const float yz = y * z;
    const float wx = w * x;
    const float wy = w * y;
    const float wz = w * z;
    m[0][0] = 1.f - 2.f * (yy + zz);
    m[0][1] = 2.f * (xy - wz);
    m[0][2] = 2.f * (xz + wy);
    m[1][0] = 2.f * (xy + wz);
    m[1][1] = 1.f - 2.f * (xx + zz);
    m[1][2] = 2.f * (yz - wx);
    m[2][0] = 2.f * (xz - wy);
    m[2][1] = 2.f * (yz + wx);
    m[2][2] = 1.f - 2.f * (xx + yy);
}

template <typename M3, typename E>
void BlendEulXYZToMat3(M3 &m, const E &eul) {
    const float cx = std::cos(eul[0]);
    const float sx = std::sin(eul[0]);
    const float cy = std::cos(eul[1]);
    const float sy = std::sin(eul[1]);
    const float cz = std::cos(eul[2]);
    const float sz = std::sin(eul[2]);
    m[0][0] = cy * cz;
    m[0][1] = -cy * sz;
    m[0][2] = sy;
    m[1][0] = cz * sx * sy + cx * sz;
    m[1][1] = cx * cz - sx * sy * sz;
    m[1][2] = -cy * sx;
    m[2][0] = -cx * cz * sy + sx * sz;
    m[2][1] = cz * sx + cx * sy * sz;
    m[2][2] = cx * cy;
}

template <typename M3, typename S>
void BlendSizeToMat3(M3 &m, const S &size) {
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            m[i][j] = (i == j) ? size[i] : 0.f;
        }
    }
}

template <typename M3>
void BlendMulM3(M3 &r, const M3 &a, const M3 &b) {
    M3 t{};
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
        }
    }
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            r[i][j] = t[i][j];
        }
    }
}

template <typename M4>
void BlendMulM4(M4 &r, const M4 &a, const M4 &b) {
    M4 t{};
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            t[i][j] = a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j];
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            r[i][j] = t[i][j];
        }
    }
}

template <typename M4>
void BlendCopyMat4ToAi(aiMatrix4x4 &out, const M4 &m) {
    // Blender m[col][row] -> Assimp row-major, same transpose as historic obmat path.
    out = aiMatrix4x4(
            m[0][0], m[1][0], m[2][0], m[3][0],
            m[0][1], m[1][1], m[2][1], m[3][1],
            m[0][2], m[1][2], m[2][2], m[3][2],
            m[0][3], m[1][3], m[2][3], m[3][3]);
}

using BlendMat3 = std::array<std::array<float, 3>, 3>;
using BlendMat4 = std::array<std::array<float, 4>, 4>;

struct ObjTrsCurves {
    std::array<const FCurve *, 3> loc{};
    std::array<const FCurve *, 3> dloc{};
    std::array<const FCurve *, 3> eul{};
    std::array<const FCurve *, 3> deul{};
    std::array<const FCurve *, 4> quat{};
    std::array<const FCurve *, 4> dquat{};
    std::array<const FCurve *, 3> scl{};
    std::array<const FCurve *, 3> dscl{};
    aiAnimBehaviour pre = aiAnimBehaviour_DEFAULT;
    aiAnimBehaviour post = aiAnimBehaviour_DEFAULT;

    bool HasAny() const {
        for (const FCurve *fc : loc) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : dloc) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : eul) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : deul) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : scl) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : dscl) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : quat) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : dquat) {
            if (fc) {
                return true;
            }
        }
        return false;
    }

    bool PreferQuat() const {
        for (const FCurve *fc : quat) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : dquat) {
            if (fc) {
                return true;
            }
        }
        return false;
    }
};

void BlendBagObjTrs(ObjTrsCurves &c, const FCurve *fc) {
    if (fc == nullptr || fc->rna_path.empty()) {
        return;
    }
    const std::string &p = fc->rna_path;
    auto take3 = [&](std::array<const FCurve *, 3> &arr) {
        if (fc->array_index >= 0 && fc->array_index < 3) {
            arr[static_cast<size_t>(fc->array_index)] = fc;
            c.pre = BlendMergeExtend(c.pre, fc->extend);
            c.post = BlendMergeExtend(c.post, fc->extend);
        }
    };
    auto take4 = [&](std::array<const FCurve *, 4> &arr) {
        if (fc->array_index >= 0 && fc->array_index < 4) {
            arr[static_cast<size_t>(fc->array_index)] = fc;
            c.pre = BlendMergeExtend(c.pre, fc->extend);
            c.post = BlendMergeExtend(c.post, fc->extend);
        }
    };
    if (p == "location") {
        take3(c.loc);
    } else if (p == "delta_location") {
        take3(c.dloc);
    } else if (p == "rotation_euler") {
        take3(c.eul);
    } else if (p == "delta_rotation_euler") {
        take3(c.deul);
    } else if (p == "rotation_quaternion") {
        take4(c.quat);
    } else if (p == "delta_rotation_quaternion") {
        take4(c.dquat);
    } else if (p == "scale") {
        take3(c.scl);
    } else if (p == "delta_scale") {
        take3(c.dscl);
    }
}

float BlendMapStripTime(float t, const NlaStrip *strip) {
    if (strip == nullptr) {
        return t;
    }
    // DNA defaults: scale=1, actstart=0. Map action time into strip window.
    const float sc = (strip->scale != 0.f) ? strip->scale : 1.f;
    return strip->start + (t - strip->actstart) * sc;
}

aiNodeAnim *BlendBuildObjectNodeAnim(const Object &obj, const bAction &act, const NlaStrip *strip) {
    std::vector<const FCurve *> fcurves;
    BlendCollectActionFCurves(act, fcurves);
    ObjTrsCurves c;
    for (const FCurve *fc : fcurves) {
        BlendBagObjTrs(c, fc);
    }
    if (!c.HasAny()) {
        return nullptr;
    }

    std::set<float> times;
    auto collect = [&](const FCurve *fc) {
        if (!fc) {
            return;
        }
        for (const BezTriple &b : fc->bezt) {
            times.insert(BlendMapStripTime(b.vec[1][0], strip));
        }
    };
    for (int i = 0; i < 3; ++i) {
        collect(c.loc[static_cast<size_t>(i)]);
        collect(c.dloc[static_cast<size_t>(i)]);
        collect(c.eul[static_cast<size_t>(i)]);
        collect(c.deul[static_cast<size_t>(i)]);
        collect(c.scl[static_cast<size_t>(i)]);
        collect(c.dscl[static_cast<size_t>(i)]);
    }
    for (int i = 0; i < 4; ++i) {
        collect(c.quat[static_cast<size_t>(i)]);
        collect(c.dquat[static_cast<size_t>(i)]);
    }
    if (times.empty()) {
        return nullptr;
    }
    if (strip != nullptr && strip->end > strip->start) {
        // Presence: clamp to strip window without inventing blend.
        std::set<float> clipped;
        for (float t : times) {
            if (t >= strip->start && t <= strip->end) {
                clipped.insert(t);
            }
        }
        if (!clipped.empty()) {
            times.swap(clipped);
        }
    }

    auto nd = std::make_unique<aiNodeAnim>();
    nd->mNodeName.Set(obj.id.name + 2, MaxNameLen - 2);
    const unsigned int nKeys = static_cast<unsigned int>(times.size());
    nd->mNumPositionKeys = nKeys;
    nd->mNumRotationKeys = nKeys;
    nd->mNumScalingKeys = nKeys;
    nd->mPositionKeys = new aiVectorKey[nd->mNumPositionKeys];
    nd->mRotationKeys = new aiQuatKey[nd->mNumRotationKeys];
    nd->mScalingKeys = new aiVectorKey[nd->mNumScalingKeys];
    nd->mPreState = c.pre;
    nd->mPostState = c.post;

    unsigned int i = 0;
    for (float tOut : times) {
        // Inverse of strip map for FCurve eval (Presence: identity if no strip).
        float tEval = tOut;
        if (strip != nullptr) {
            const float sc = (strip->scale != 0.f) ? strip->scale : 1.f;
            tEval = strip->actstart + (tOut - strip->start) / sc;
        }

        std::array<float, 3> loc = { obj.loc[0], obj.loc[1], obj.loc[2] };
        std::array<float, 3> dloc = { obj.dloc[0], obj.dloc[1], obj.dloc[2] };
        std::array<float, 3> eul = { obj.rot[0], obj.rot[1], obj.rot[2] };
        std::array<float, 3> deul = { obj.drot[0], obj.drot[1], obj.drot[2] };
        std::array<float, 4> quat = { obj.quat[0], obj.quat[1], obj.quat[2], obj.quat[3] };
        std::array<float, 4> dquat = { obj.dquat[0], obj.dquat[1], obj.dquat[2], obj.dquat[3] };
        std::array<float, 3> scl = { obj.scale[0], obj.scale[1], obj.scale[2] };
        std::array<float, 3> dscl = { obj.dscale[0], obj.dscale[1], obj.dscale[2] };

        for (int a = 0; a < 3; ++a) {
            const size_t ai = static_cast<size_t>(a);
            if (c.loc[ai]) {
                loc[ai] = BlendEvalFCurve(*c.loc[ai], tEval);
            }
            if (c.dloc[ai]) {
                dloc[ai] = BlendEvalFCurve(*c.dloc[ai], tEval);
            }
            if (c.eul[ai]) {
                eul[ai] = BlendEvalFCurve(*c.eul[ai], tEval);
            }
            if (c.deul[ai]) {
                deul[ai] = BlendEvalFCurve(*c.deul[ai], tEval);
            }
            if (c.scl[ai]) {
                scl[ai] = BlendEvalFCurve(*c.scl[ai], tEval);
            }
            if (c.dscl[ai]) {
                dscl[ai] = BlendEvalFCurve(*c.dscl[ai], tEval);
            }
        }
        for (int a = 0; a < 4; ++a) {
            const size_t ai = static_cast<size_t>(a);
            if (c.quat[ai]) {
                quat[ai] = BlendEvalFCurve(*c.quat[ai], tEval);
            }
            if (c.dquat[ai]) {
                dquat[ai] = BlendEvalFCurve(*c.dquat[ai], tEval);
            }
        }

        const aiVector3D p(loc[0] + dloc[0], loc[1] + dloc[1], loc[2] + dloc[2]);
        const aiVector3D s(scl[0] * dscl[0], scl[1] * dscl[1], scl[2] * dscl[2]);

        aiQuaternion q;
        if (c.PreferQuat()) {
            // Blender quat is (w,x,y,z); multiply base * delta when delta curves present.
            aiQuaternion q0(quat[0], quat[1], quat[2], quat[3]);
            if (c.dquat[0] || c.dquat[1] || c.dquat[2] || c.dquat[3]) {
                aiQuaternion qd(dquat[0], dquat[1], dquat[2], dquat[3]);
                q = q0 * qd;
            } else {
                q = q0;
            }
        } else {
            std::array<float, 3> er = { eul[0] + deul[0], eul[1] + deul[1], eul[2] + deul[2] };
            BlendMat3 rmat{};
            BlendEulXYZToMat3(rmat, er);
            aiMatrix3x3 mat;
            mat.a1 = rmat[0][0];
            mat.a2 = rmat[0][1];
            mat.a3 = rmat[0][2];
            mat.b1 = rmat[1][0];
            mat.b2 = rmat[1][1];
            mat.b3 = rmat[1][2];
            mat.c1 = rmat[2][0];
            mat.c2 = rmat[2][1];
            mat.c3 = rmat[2][2];
            q = aiQuaternion(mat);
        }

        nd->mPositionKeys[i].mTime = tOut;
        nd->mPositionKeys[i].mValue = p;
        nd->mRotationKeys[i].mTime = tOut;
        nd->mRotationKeys[i].mValue = q;
        nd->mScalingKeys[i].mTime = tOut;
        nd->mScalingKeys[i].mValue = s;
        ++i;
    }
    return nd.release();
}

void BlendPushObjectActionAnim(std::vector<aiAnimation *> &anims, const Object &obj, const bAction &act,
        const NlaStrip *strip) {
    aiNodeAnim *channel = BlendBuildObjectNodeAnim(obj, act, strip);
    if (channel == nullptr) {
        return;
    }
    auto *anim = new aiAnimation();
    anim->mName.Set(act.id.name[0] ? act.id.name + 2 : (obj.id.name + 2), MaxNameLen - 2);
    anim->mTicksPerSecond = 24.0;
    anim->mNumChannels = 1;
    anim->mChannels = new aiNodeAnim *[1];
    anim->mChannels[0] = channel;
    double tmax = 0.0;
    for (unsigned int k = 0; k < channel->mNumPositionKeys; ++k) {
        tmax = std::max(tmax, channel->mPositionKeys[k].mTime);
    }
    if (strip != nullptr && strip->end > strip->start) {
        tmax = std::max(tmax, static_cast<double>(strip->end));
    }
    anim->mDuration = tmax;
    anims.push_back(anim);
}

bool BlendParsePoseBoneRnaPath(std::string_view path, std::string &boneName, std::string &prop) {
    constexpr std::string_view kPrefix = "pose.bones[\"";
    if (path.size() <= kPrefix.size() || path.compare(0, kPrefix.size(), kPrefix) != 0) {
        return false;
    }
    const size_t endName = path.find("\"].", kPrefix.size());
    if (endName == std::string::npos) {
        return false;
    }
    boneName.assign(path.data() + kPrefix.size(), endName - kPrefix.size());
    prop.assign(path.data() + endName + 3, path.size() - (endName + 3));
    return !boneName.empty() && !prop.empty();
}

struct BlendPoseBoneCurves {
    std::array<const FCurve *, 3> loc{};
    std::array<const FCurve *, 3> eul{};
    std::array<const FCurve *, 4> quat{};
    std::array<const FCurve *, 3> scl{};
    aiAnimBehaviour pre = aiAnimBehaviour_DEFAULT;
    aiAnimBehaviour post = aiAnimBehaviour_DEFAULT;

    bool HasAny() const {
        for (const FCurve *fc : loc) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : eul) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : scl) {
            if (fc) {
                return true;
            }
        }
        for (const FCurve *fc : quat) {
            if (fc) {
                return true;
            }
        }
        return false;
    }
    bool PreferQuat() const {
        for (const FCurve *fc : quat) {
            if (fc) {
                return true;
            }
        }
        return false;
    }
};

void BlendPoseBasisToMat4(const BlendPoseBoneCurves &c, float t, BlendMat4 &r_mat) {
    std::array<float, 3> loc = { 0.f, 0.f, 0.f };
    std::array<float, 3> eul = { 0.f, 0.f, 0.f };
    std::array<float, 4> quat = { 1.f, 0.f, 0.f, 0.f };
    std::array<float, 3> scl = { 1.f, 1.f, 1.f };
    for (int a = 0; a < 3; ++a) {
        const size_t ai = static_cast<size_t>(a);
        if (c.loc[ai]) {
            loc[ai] = BlendEvalFCurve(*c.loc[ai], t);
        }
        if (c.eul[ai]) {
            eul[ai] = BlendEvalFCurve(*c.eul[ai], t);
        }
        if (c.scl[ai]) {
            scl[ai] = BlendEvalFCurve(*c.scl[ai], t);
        }
    }
    for (int a = 0; a < 4; ++a) {
        const size_t ai = static_cast<size_t>(a);
        if (c.quat[ai]) {
            quat[ai] = BlendEvalFCurve(*c.quat[ai], t);
        }
    }
    BlendMat3 smat{};
    BlendMat3 rmat{};
    BlendMat3 tmat{};
    BlendSizeToMat3(smat, scl);
    if (c.PreferQuat()) {
        BlendQuatToMat3(rmat, quat);
    } else {
        BlendEulXYZToMat3(rmat, eul);
    }
    BlendMulM3(tmat, rmat, smat);
    BlendIdentityM4(r_mat);
    for (unsigned i = 0; i < 3; ++i) {
        for (unsigned j = 0; j < 3; ++j) {
            r_mat[i][j] = tmat[i][j];
        }
        r_mat[i][3] = loc[i];
    }
}

const Bone *BlendCastBone(const ElemBase *e) {
    if (e == nullptr) {
        return nullptr;
    }
    if (e->dna_type != nullptr && !BlendCStrEq(e->dna_type, "Bone")) {
        return nullptr;
    }
    return static_cast<const Bone *>(e);
}

bool BlendWalkBonesForName(const Bone *b, const Bone *p, const std::string &boneName,
        BlendPtrVisit &bonesSeen, const Bone *&found, const Bone *&parent) {
    if (b == nullptr || !bonesSeen.enter(b)) {
        return false;
    }
    if (boneName == (b->name[0] ? BlendBoundedString(b->name) : std::string())) {
        found = b;
        parent = p;
        return true;
    }
    BlendPtrVisit kids;
    for (std::shared_ptr<ElemBase> cur = b->childbase.first; cur && kids.enter(cur.get());) {
        const Bone *ch = BlendCastBone(cur.get());
        if (ch == nullptr) {
            break;
        }
        if (BlendWalkBonesForName(ch, b, boneName, bonesSeen, found, parent)) {
            return true;
        }
        cur = ch->next;
    }
    return false;
}

bool BlendArmatureBoneRestLocal(const bArmature &arm, const std::string &boneName, BlendMat4 &out) {
    const Bone *found = nullptr;
    const Bone *parent = nullptr;
    BlendPtrVisit bonesSeen;
    BlendPtrVisit bones;
    for (std::shared_ptr<ElemBase> cur = arm.bonebase.first; cur && bones.enter(cur.get());) {
        const Bone *b = BlendCastBone(cur.get());
        if (b == nullptr) {
            break;
        }
        if (BlendWalkBonesForName(b, nullptr, boneName, bonesSeen, found, parent)) {
            break;
        }
        cur = b->next;
    }
    if (found == nullptr) {
        return false;
    }
    if (parent == nullptr) {
        for (unsigned i = 0; i < 4; ++i) {
            for (unsigned j = 0; j < 4; ++j) {
                out[i][j] = found->arm_mat[i][j];
            }
        }
        return true;
    }
    aiMatrix4x4 parentAi;
    aiMatrix4x4 boneAi;
    BlendCopyMat4ToAi(parentAi, parent->arm_mat);
    BlendCopyMat4ToAi(boneAi, found->arm_mat);
    const aiMatrix4x4 localAi = parentAi.Inverse() * boneAi;
    for (unsigned i = 0; i < 4; ++i) {
        for (unsigned j = 0; j < 4; ++j) {
            out[i][j] = localAi[j][i];
        }
    }
    return true;
}

aiNodeAnim *BlendBuildPoseBoneNodeAnim(const std::string &nodeName, const BlendMat4 &restLocal,
        const BlendPoseBoneCurves &c, const NlaStrip *strip) {
    std::set<float> times;
    auto collect = [&](const FCurve *fc) {
        if (!fc) {
            return;
        }
        for (const BezTriple &b : fc->bezt) {
            times.insert(BlendMapStripTime(b.vec[1][0], strip));
        }
    };
    for (int i = 0; i < 3; ++i) {
        collect(c.loc[static_cast<size_t>(i)]);
        collect(c.eul[static_cast<size_t>(i)]);
        collect(c.scl[static_cast<size_t>(i)]);
    }
    for (int i = 0; i < 4; ++i) {
        collect(c.quat[static_cast<size_t>(i)]);
    }
    if (times.empty()) {
        return nullptr;
    }
    if (strip != nullptr && strip->end > strip->start) {
        std::set<float> clipped;
        for (float t : times) {
            if (t >= strip->start && t <= strip->end) {
                clipped.insert(t);
            }
        }
        if (!clipped.empty()) {
            times.swap(clipped);
        }
    }

    auto nd = std::make_unique<aiNodeAnim>();
    nd->mNodeName.Set(nodeName);
    const unsigned int nKeys = static_cast<unsigned int>(times.size());
    nd->mNumPositionKeys = nKeys;
    nd->mNumRotationKeys = nKeys;
    nd->mNumScalingKeys = nKeys;
    nd->mPositionKeys = new aiVectorKey[nd->mNumPositionKeys];
    nd->mRotationKeys = new aiQuatKey[nd->mNumRotationKeys];
    nd->mScalingKeys = new aiVectorKey[nd->mNumScalingKeys];
    nd->mPreState = c.pre;
    nd->mPostState = c.post;

    unsigned idx = 0;
    for (float tOut : times) {
        float tEval = tOut;
        if (strip != nullptr) {
            const float sc = (strip->scale != 0.f) ? strip->scale : 1.f;
            tEval = strip->actstart + (tOut - strip->start) / sc;
        }
        BlendMat4 pose{};
        BlendMat4 composed{};
        BlendPoseBasisToMat4(c, tEval, pose);
        BlendMulM4(composed, restLocal, pose);
        aiMatrix4x4 ai;
        BlendCopyMat4ToAi(ai, composed);
        aiVector3D p;
        aiVector3D s;
        aiQuaternion q;
        ai.Decompose(s, q, p);
        nd->mPositionKeys[idx].mTime = tOut;
        nd->mPositionKeys[idx].mValue = p;
        nd->mRotationKeys[idx].mTime = tOut;
        nd->mRotationKeys[idx].mValue = q;
        nd->mScalingKeys[idx].mTime = tOut;
        nd->mScalingKeys[idx].mValue = s;
        ++idx;
    }
    return nd.release();
}

void BlendPushArmatureActionAnim(std::vector<aiAnimation *> &anims, const Object &obj, const bAction &act,
        ConversionData &conv_data, const NlaStrip *strip) {
    if (!obj.data || (obj.data->dna_type != nullptr && !BlendCStrEq(obj.data->dna_type, "bArmature"))) {
        return;
    }
    auto *arm = static_cast<const bArmature *>(obj.data.get());
    const std::string armName = BlendBoundedString(obj.id.name + 2, MaxNameLen - 2);
    const auto nameIt = conv_data.armatureBoneNodeNames.find(armName);
    if (nameIt == conv_data.armatureBoneNodeNames.end() || nameIt->second.empty()) {
        return;
    }

    std::vector<const FCurve *> fcurves;
    BlendCollectActionFCurves(act, fcurves);
    if (fcurves.empty()) {
        return;
    }

    std::unordered_map<std::string, BlendPoseBoneCurves> byBone;
    for (const FCurve *fc : fcurves) {
        if (fc == nullptr) {
            continue;
        }
        std::string boneName;
        std::string prop;
        if (!BlendParsePoseBoneRnaPath(fc->rna_path, boneName, prop)) {
            continue;
        }
        if (nameIt->second.find(boneName) == nameIt->second.end()) {
            continue;
        }
        BlendPoseBoneCurves &bag = byBone[boneName];
        if (prop == "location" && fc->array_index >= 0 && fc->array_index < 3) {
            bag.loc[static_cast<size_t>(fc->array_index)] = fc;
            bag.pre = BlendMergeExtend(bag.pre, fc->extend);
            bag.post = BlendMergeExtend(bag.post, fc->extend);
        } else if (prop == "rotation_euler" && fc->array_index >= 0 && fc->array_index < 3) {
            bag.eul[static_cast<size_t>(fc->array_index)] = fc;
            bag.pre = BlendMergeExtend(bag.pre, fc->extend);
            bag.post = BlendMergeExtend(bag.post, fc->extend);
        } else if (prop == "rotation_quaternion" && fc->array_index >= 0 && fc->array_index < 4) {
            bag.quat[static_cast<size_t>(fc->array_index)] = fc;
            bag.pre = BlendMergeExtend(bag.pre, fc->extend);
            bag.post = BlendMergeExtend(bag.post, fc->extend);
        } else if (prop == "scale" && fc->array_index >= 0 && fc->array_index < 3) {
            bag.scl[static_cast<size_t>(fc->array_index)] = fc;
            bag.pre = BlendMergeExtend(bag.pre, fc->extend);
            bag.post = BlendMergeExtend(bag.post, fc->extend);
        }
    }
    if (byBone.empty()) {
        return;
    }

    std::vector<aiNodeAnim *> channels;
    double tmax = 0.0;
    for (const auto &[boneKey, boneCurves] : byBone) {
        BlendMat4 restLocal{};
        if (!BlendArmatureBoneRestLocal(*arm, boneKey, restLocal)) {
            continue;
        }
        const auto nodeNameIt = nameIt->second.find(boneKey);
        if (nodeNameIt == nameIt->second.end()) {
            continue;
        }
        aiNodeAnim *ch = BlendBuildPoseBoneNodeAnim(nodeNameIt->second, restLocal, boneCurves, strip);
        if (ch == nullptr) {
            continue;
        }
        for (unsigned int k = 0; k < ch->mNumPositionKeys; ++k) {
            tmax = std::max(tmax, ch->mPositionKeys[k].mTime);
        }
        channels.push_back(ch);
    }
    if (channels.empty()) {
        return;
    }
    if (strip != nullptr && strip->end > strip->start) {
        tmax = std::max(tmax, static_cast<double>(strip->end));
    }

    auto *anim = new aiAnimation();
    if (act.id.name[0]) {
        anim->mName.Set(act.id.name + 2, MaxNameLen - 2);
    } else {
        anim->mName.Set(armName);
    }
    anim->mTicksPerSecond = 24.0;
    anim->mDuration = tmax;
    anim->mNumChannels = static_cast<unsigned int>(channels.size());
    anim->mChannels = new aiNodeAnim *[anim->mNumChannels];
    std::copy(channels.begin(), channels.end(), anim->mChannels);
    anims.push_back(anim);
}

void BlendForEachObjectAction(const Object &obj,
        const std::function<void(const std::shared_ptr<bAction> &, const NlaStrip *)> &fn) {
    if (!obj.adt) {
        return;
    }
    std::set<std::pair<const bAction *, const NlaStrip *>> seen;
    auto tryAct = [&](const std::shared_ptr<bAction> &act, const NlaStrip *strip) {
        if (!act || !seen.insert({ act.get(), strip }).second) {
            return;
        }
        fn(act, strip);
    };
    tryAct(obj.adt->action, nullptr);
    BlendPtrVisit tracks;
    for (std::shared_ptr<ElemBase> tcur = obj.adt->nla_tracks.first; tcur && tracks.enter(tcur.get());) {
        const NlaTrack *track = nullptr;
        if (tcur->dna_type == nullptr || BlendCStrEq(tcur->dna_type, "NlaTrack")) {
            track = static_cast<const NlaTrack *>(tcur.get());
        }
        if (track == nullptr) {
            break;
        }
        BlendPtrVisit strips;
        for (std::shared_ptr<ElemBase> scur = track->strips.first; scur && strips.enter(scur.get());) {
            const NlaStrip *strip = nullptr;
            if (scur->dna_type == nullptr || BlendCStrEq(scur->dna_type, "NlaStrip")) {
                strip = static_cast<const NlaStrip *>(scur.get());
            }
            if (strip == nullptr) {
                break;
            }
            tryAct(strip->act, strip);
            scur = strip->next;
        }
        tcur = track->next;
    }
}

std::vector<std::string> BlendCollectVGroupNames(const Object &obj, const Mesh &mesh) {
    std::vector<std::string> names;
    auto pushList = [&](const ListBase &lb) {
        BlendPtrVisit groups;
        for (std::shared_ptr<ElemBase> cur = lb.first; cur && groups.enter(cur.get());) {
            const bDeformGroup *dg = nullptr;
            if (cur->dna_type == nullptr || BlendCStrEq(cur->dna_type, "bDeformGroup")) {
                dg = static_cast<const bDeformGroup *>(cur.get());
            }
            if (dg == nullptr) {
                break;
            }
            names.emplace_back(dg->name);
            cur = dg->next;
        }
    };
    if (mesh.vertex_group_names.first) {
        pushList(mesh.vertex_group_names);
    } else if (obj.defbase.first) {
        pushList(obj.defbase);
    }
    return names;
}

const ArmatureModifierData *BlendFindArmatureModifier(const Object &obj) {
    BlendPtrVisit mods;
    for (std::shared_ptr<ElemBase> node = obj.modifiers.first;
            node && mods.enter(node.get());
            node = BlendDnaListNext(*node)) {
        const char *hull = node->converted_hull != nullptr ? node->converted_hull : node->dna_type;
        if (hull != nullptr && BlendCStrEq(hull, "ArmatureModifierData")) {
            return static_cast<const ArmatureModifierData *>(node.get());
        }
        const ModifierData *header = BlendModifierHeader(*node);
        if (header != nullptr && header->type == ModifierData::eModifierType_Armature &&
                hull != nullptr && BlendCStrEq(hull, "GenericModifierData")) {
            // Header-only: cannot resolve Object* - skip (no invent).
            continue;
        }
    }
    return nullptr;
}

const bPoseChannel *BlendCastPoseChannel(const ElemBase *e) {
    if (e == nullptr) {
        return nullptr;
    }
    if (e->dna_type != nullptr && !BlendCStrEq(e->dna_type, "bPoseChannel")) {
        return nullptr;
    }
    return static_cast<const bPoseChannel *>(e);
}

/** True when Object.pose has any authored constraint DNA. */
bool BlendArmatureHasPoseConstraints(const Object *armObj) {
    if (armObj == nullptr || !armObj->pose) {
        return false;
    }
    BlendPtrVisit chans;
    for (std::shared_ptr<ElemBase> cur = armObj->pose->chanbase.first; cur && chans.enter(cur.get());) {
        const bPoseChannel *ch = BlendCastPoseChannel(cur.get());
        if (ch == nullptr) {
            break;
        }
        if (ch->constraints.first) {
            return true;
        }
        cur = ch->next;
    }
    return false;
}

/**
 * Assimp typed aiBone is linear blend skinning from vertex groups.
 * Blender envelope, Preserve Volume (ARM_DEF_QUATERNION), and pose constraints
 * are not Assimp typed skinning. Unread deformflag is not treated as VGROUP.
 */
bool BlendArmatureDeformIsAssimpLinearBlend(const ArmatureModifierData *amd, const Object *armObj) {
    constexpr short kArmDefVGroup = 1; // DNA_armature_types.h ARM_DEF_VGROUP
    constexpr short kArmDefEnvelope = 2; // ARM_DEF_ENVELOPE
    constexpr short kArmDefQuaternion = 4; // ARM_DEF_QUATERNION
    if (amd == nullptr || !amd->hasDeformflag) {
        return false;
    }
    const short flag = amd->deformflag;
    if ((flag & kArmDefQuaternion) != 0 || (flag & kArmDefEnvelope) != 0) {
        return false;
    }
    if ((flag & kArmDefVGroup) == 0) {
        return false;
    }
    if (BlendArmatureHasPoseConstraints(armObj)) {
        return false;
    }
    return true;
}

bool BlendParseShapeKeyValuePath(std::string_view path, std::string &keyName) {
    // data.shape_keys.key_blocks["Name"].value  OR  key_blocks["Name"].value
    constexpr std::string_view kDq = "key_blocks[\"";
    constexpr std::string_view kSq = "key_blocks['";
    const std::array<std::string_view, 2> markers = { kDq, kSq };
    for (std::string_view m : markers) {
        const size_t pos = path.find(m);
        if (pos == std::string::npos) {
            continue;
        }
        const size_t start = pos + m.size();
        const char endCh = (m.back() == '"') ? '"' : '\'';
        const size_t end = path.find(endCh, start);
        if (end == std::string::npos) {
            continue;
        }
        if (path.find(".value", end) == std::string::npos) {
            continue;
        }
        keyName.assign(path.data() + start, end - start);
        return !keyName.empty();
    }
    return false;
}

void BlendCollectAdtFCurves(const std::shared_ptr<AnimData> &adt, std::vector<const FCurve *> &fcurves) {
    if (!adt) {
        return;
    }
    auto grab = [&](const std::shared_ptr<bAction> &act) {
        if (!act) {
            return;
        }
        BlendCollectActionFCurves(*act, fcurves);
    };
    grab(adt->action);
    BlendPtrVisit tracks;
    for (std::shared_ptr<ElemBase> tcur = adt->nla_tracks.first; tcur && tracks.enter(tcur.get());) {
        const NlaTrack *track = (tcur->dna_type == nullptr || BlendCStrEq(tcur->dna_type, "NlaTrack")) ?
                                        static_cast<const NlaTrack *>(tcur.get()) :
                                        nullptr;
        if (track == nullptr) {
            break;
        }
        BlendPtrVisit strips;
        for (std::shared_ptr<ElemBase> scur = track->strips.first; scur && strips.enter(scur.get());) {
            const NlaStrip *strip = (scur->dna_type == nullptr || BlendCStrEq(scur->dna_type, "NlaStrip")) ?
                                            static_cast<const NlaStrip *>(scur.get()) :
                                            nullptr;
            if (strip == nullptr) {
                break;
            }
            grab(strip->act);
            scur = strip->next;
        }
        tcur = track->next;
    }
}

void BlendCollectBonesRecursive(const Bone *b, BlendPtrVisit &bonesSeen,
        std::unordered_map<std::string, const Bone *> &bones) {
    if (b == nullptr || !bonesSeen.enter(b)) {
        return;
    }
    bones[BlendBoundedString(b->name)] = b;
    BlendPtrVisit kids;
    for (std::shared_ptr<ElemBase> cur = b->childbase.first; cur && kids.enter(cur.get());) {
        const Bone *ch = BlendCastBone(cur.get());
        if (ch == nullptr) {
            break;
        }
        BlendCollectBonesRecursive(ch, bonesSeen, bones);
        cur = ch->next;
    }
}

} // namespace

void Assimp::Blender::BlendConvertObjectAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data) {
    if (conv_data.trs_anim_objects.empty()) {
        return;
    }
    for (const Object *obj : conv_data.trs_anim_objects) {
        if (obj == nullptr) {
            continue;
        }
        BlendForEachObjectAction(*obj, [&](const std::shared_ptr<bAction> &act, const NlaStrip *strip) {
            BlendPushObjectActionAnim(anims, *obj, *act, strip);
        });
    }
}

void Assimp::Blender::BlendConvertArmatureAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data) {
    if (conv_data.armature_objects.empty()) {
        return;
    }
    for (const Object *obj : conv_data.armature_objects) {
        if (obj == nullptr) {
            continue;
        }
        BlendForEachObjectAction(*obj, [&](const std::shared_ptr<bAction> &act, const NlaStrip *strip) {
            BlendPushArmatureActionAnim(anims, *obj, *act, conv_data, strip);
        });
    }
}

void Assimp::Blender::BlendConvertShapeKeyAnimations(std::vector<aiAnimation *> &anims, ConversionData &conv_data) {
    for (const ConversionData::ShapeKeyMeshRef &ref : conv_data.shapeKeyMeshes) {
        if (ref.key == nullptr || ref.keyNames.empty()) {
            continue;
        }
        std::vector<const FCurve *> fcurves;
        BlendCollectAdtFCurves(ref.key->adt, fcurves);
        if (ref.obj) {
            BlendCollectAdtFCurves(ref.obj->adt, fcurves);
        }

        std::unordered_map<std::string, const FCurve *> byKey;
        for (const FCurve *fc : fcurves) {
            if (fc == nullptr) {
                continue;
            }
            std::string kn;
            if (!BlendParseShapeKeyValuePath(fc->rna_path, kn)) {
                continue;
            }
            byKey[kn] = fc;
        }
        if (byKey.empty()) {
            continue;
        }

        std::set<float> times;
        for (const auto &[keyName, curve] : byKey) {
            (void)keyName;
            for (const BezTriple &b : curve->bezt) {
                times.insert(b.vec[1][0]);
            }
        }
        if (times.empty()) {
            continue;
        }

        auto morph = std::make_unique<aiMeshMorphAnim>();
        morph->mName.Set(ref.meshName);
        morph->mNumKeys = static_cast<unsigned int>(times.size());
        morph->mKeys = new aiMeshMorphKey[morph->mNumKeys];
        unsigned ki = 0;
        double tmax = 0.0;
        for (float t : times) {
            aiMeshMorphKey &mk = morph->mKeys[ki++];
            mk.mTime = t;
            mk.mNumValuesAndWeights = static_cast<unsigned int>(ref.keyNames.size());
            mk.mValues = new unsigned int[mk.mNumValuesAndWeights];
            mk.mWeights = new double[mk.mNumValuesAndWeights];
            for (unsigned ti = 0; ti < mk.mNumValuesAndWeights; ++ti) {
                mk.mValues[ti] = ti;
                mk.mWeights[ti] = 0.0;
                const auto it = byKey.find(ref.keyNames[ti]);
                if (it != byKey.end()) {
                    mk.mWeights[ti] = BlendEvalFCurve(*it->second, t);
                }
            }
            tmax = std::max(tmax, static_cast<double>(t));
        }

        auto *anim = new aiAnimation();
        anim->mName.Set(ref.meshName + "_ShapeKeys");
        anim->mTicksPerSecond = 24.0;
        anim->mDuration = tmax;
        anim->mNumMorphMeshChannels = 1;
        anim->mMorphMeshChannels = new aiMeshMorphAnim *[1];
        anim->mMorphMeshChannels[0] = morph.release();
        anims.push_back(anim);
    }
}

std::string Assimp::Blender::BlendArmatureBoneNodeName(const std::string &armName, const std::string &boneName) {
    return armName + "|" + boneName;
}

void Assimp::Blender::BlendAttachMeshBones(aiMesh *out, const Object &obj, const Mesh &mesh,
        const std::vector<int> &outToSrcVert) {
    if (out == nullptr || mesh.dvert.empty() || outToSrcVert.empty()) {
        return;
    }
    const ArmatureModifierData *amd = BlendFindArmatureModifier(obj);
    if (amd == nullptr) {
        return;
    }
    const Object *armObj = amd->object;
    if (armObj == nullptr || !armObj->data ||
            (armObj->data->dna_type != nullptr && !BlendCStrEq(armObj->data->dna_type, "bArmature"))) {
        return;
    }
    if (!BlendArmatureDeformIsAssimpLinearBlend(amd, armObj)) {
        return;
    }
    auto *arm = static_cast<const bArmature *>(armObj->data.get());
    const std::vector<std::string> vgroups = BlendCollectVGroupNames(obj, mesh);
    if (vgroups.empty()) {
        return;
    }

    // Map bone name -> rest arm_mat
    std::unordered_map<std::string, const Bone *> bones;
    BlendPtrVisit bonesSeen;
    BlendPtrVisit boneVisit;
    for (std::shared_ptr<ElemBase> cur = arm->bonebase.first; cur && boneVisit.enter(cur.get());) {
        const Bone *b = BlendCastBone(cur.get());
        if (b == nullptr) {
            break;
        }
        BlendCollectBonesRecursive(b, bonesSeen, bones);
        cur = b->next;
    }

    std::vector<std::vector<aiVertexWeight>> weights(vgroups.size());
    for (unsigned outVi = 0; outVi < outToSrcVert.size() && outVi < out->mNumVertices; ++outVi) {
        const int src = outToSrcVert[outVi];
        if (src < 0 || static_cast<size_t>(src) >= mesh.dvert.size()) {
            continue;
        }
        const MDeformVert &dv = mesh.dvert[static_cast<size_t>(src)];
        for (const MDeformWeight &w : dv.dw) {
            if (w.def_nr < 0 || static_cast<size_t>(w.def_nr) >= vgroups.size()) {
                continue;
            }
            if (w.weight <= 0.f) {
                continue;
            }
            weights[static_cast<size_t>(w.def_nr)].push_back(aiVertexWeight(outVi, w.weight));
        }
    }

    std::vector<aiBone *> boneList;
    for (size_t gi = 0; gi < vgroups.size(); ++gi) {
        if (weights[gi].empty()) {
            continue;
        }
        const auto bit = bones.find(vgroups[gi]);
        if (bit == bones.end()) {
            continue; // VGroup without matching bone - skip (no invent)
        }
        auto *bone = new aiBone();
        // Same name BlendEmitBoneNodeTree writes, even if the mesh is converted first.
        const std::string armName = BlendBoundedString(armObj->id.name + 2, MaxNameLen - 2);
        bone->mName.Set(BlendArmatureBoneNodeName(armName, vgroups[gi]));
        bone->mNumWeights = static_cast<unsigned int>(weights[gi].size());
        bone->mWeights = new aiVertexWeight[bone->mNumWeights];
        std::copy(weights[gi].begin(), weights[gi].end(), bone->mWeights);
        // Inverse bind: inverse(bone.arm_mat) from DNA rest (armature space).
        aiMatrix4x4 armMat;
        BlendCopyMat4ToAi(armMat, bit->second->arm_mat);
        bone->mOffsetMatrix = armMat.Inverse();
        boneList.push_back(bone);
    }
    if (boneList.empty()) {
        return;
    }
    out->mNumBones = static_cast<unsigned int>(boneList.size());
    out->mBones = new aiBone *[out->mNumBones];
    std::copy(boneList.begin(), boneList.end(), out->mBones);
}

void Assimp::Blender::BlendAttachShapeKeyTargets(aiMesh *out, const Object *obj, const Mesh &mesh,
        const std::vector<int> &outToSrcVert, ConversionData &conv_data) {
    if (out == nullptr || !mesh.key || outToSrcVert.empty()) {
        return;
    }
    const Key &key = *mesh.key;
    std::vector<const KeyBlock *> blocks;
    BlendPtrVisit blocksVisit;
    for (std::shared_ptr<ElemBase> cur = key.block.first; cur && blocksVisit.enter(cur.get());) {
        const KeyBlock *kb = nullptr;
        if (cur->dna_type == nullptr || BlendCStrEq(cur->dna_type, "KeyBlock")) {
            kb = static_cast<const KeyBlock *>(cur.get());
        }
        if (kb == nullptr) {
            break;
        }
        blocks.push_back(kb);
        cur = kb->next;
    }
    if (blocks.size() < 2) {
        return; // need basis + at least one target
    }

    std::vector<aiAnimMesh *> targets;
    std::vector<std::string> names;
    // Skip basis (first block).
    for (size_t bi = 1; bi < blocks.size(); ++bi) {
        const KeyBlock *kb = blocks[bi];
        if (kb->co.size() < static_cast<size_t>(mesh.totvert) * 3u) {
            continue; // incomplete DNA - skip (no invent)
        }
        aiAnimMesh *am = aiCreateAnimMesh(out);
        if (am == nullptr) {
            continue;
        }
        am->mName.Set(kb->name, sizeof(kb->name));
        am->mWeight = kb->curval;
        // Blender shape keys are relative offsets from basis.
        out->mMethod = aiMorphingMethod_MORPH_RELATIVE;
        for (unsigned vi = 0; vi < out->mNumVertices && vi < outToSrcVert.size(); ++vi) {
            const int src = outToSrcVert[vi];
            if (src < 0 || src >= mesh.totvert) {
                continue;
            }
            const size_t o = static_cast<size_t>(src) * 3u;
            am->mVertices[vi] = aiVector3D(kb->co[o], kb->co[o + 1], kb->co[o + 2]);
        }
        targets.push_back(am);
        names.emplace_back(BlendBoundedString(kb->name));
    }
    if (targets.empty()) {
        return;
    }
    out->mNumAnimMeshes = static_cast<unsigned int>(targets.size());
    out->mAnimMeshes = new aiAnimMesh *[out->mNumAnimMeshes];
    std::copy(targets.begin(), targets.end(), out->mAnimMeshes);

    ConversionData::ShapeKeyMeshRef ref;
    ref.meshName = out->mName.C_Str();
    ref.keyNames = std::move(names);
    ref.key = mesh.key.get();
    ref.obj = obj;
    conv_data.shapeKeyMeshes.push_back(std::move(ref));
}

void Assimp::Blender::BlendAttachMeshCacheAnim(aiMesh * /*out*/, const Object & /*obj*/,
        const Mesh & /*mesh*/, ConversionData & /*conv_data*/,
        const std::vector<int> & /*outToSrcVert*/, std::vector<aiAnimation *> & /*anims*/) {
    // Assimp does not decode MDD/PC2 today. Host bind = BLEND_mesh_cache.cachePath
    // + mesh sidecar srcVert (BLEND_srcVert): pos[i] = MDD[frame][srcVert[i]].
    //
    // A future typed decode could be correct IF it does not clash with that Host
    // path, e.g.:
    // - do not dump every MDD frame as aiAnimMesh morph targets (Host morph is
    //   shape-keys / mMorphMeshChannels only; absolute MDD frames as morphs
    //   inflate targets and can double-deform with mesh_cache);
    // - do not invent a parallel *_MeshCache aiMeshAnim that Host ignores while
    //   still polluting mAnimMeshes;
    // - if emitting typed morph/mesh anim, gate so Host mesh_cache OR typed is
    //   sole consumer (Presence flag / skip when BLEND_mesh_cache already binds
    //   the same object), and map verts via the same DNA corner indices as
    //   srcVert; drive timing from MeshCache eval_frame / AnimSC, not a second
    //   clock.
    // Until then: leave this a no-op; Sidecar + Host MDD load is the contract.
}

#endif // ASSIMP_BUILD_NO_BLEND_IMPORTER
