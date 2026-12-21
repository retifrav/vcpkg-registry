// The shaders, inputs and expected values of the cases below are taken from Dawn's end2end tests
// at `chromium/8195` (906458871d19b28c4a6f518dfd441be46c32f1ba), from these files in
// src/dawn/tests/end2end/, which carry the copyright notices and the license below:
//
// ShaderMatrixLowering.cpp:       Copyright 2026 The Dawn & Tint Authors
// ShaderTests.cpp:                Copyright 2021 The Dawn & Tint Authors
// PolyfillBuiltinSimpleTests.cpp: Copyright 2025 The Dawn & Tint Authors
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
// 1. Redistributions of source code must retain the above copyright notice, this
//    list of conditions and the following disclaimer.
//
// 2. Redistributions in binary form must reproduce the above copyright notice,
//    this list of conditions and the following disclaimer in the documentation
//    and/or other materials provided with the distribution.
//
// 3. Neither the name of the copyright holder nor the names of its
//    contributors may be used to endorse or promote products derived from
//    this software without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
// DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
// FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
// DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
// SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
// CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
// OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
// OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

#include "cases.h"

#include <cstring>
#include <initializer_list>

namespace dawntest
{
    namespace
    {
        const wgpu::BufferUsage kStorageOut = wgpu::BufferUsage::Storage | wgpu::BufferUsage::CopySrc;

        std::vector<uint32_t> floats(std::initializer_list<float> values)
        {
            std::vector<uint32_t> words;
            for (float value : values)
            {
                uint32_t word;
                std::memcpy(&word, &value, sizeof(word));
                words.push_back(word);
            }
            return words;
        }

        // the four Mali tests (crbug 589368929) differ only in how `carried` is declared and used
        Case maliCase(const char *name, const char *carriedType, const char *carriedValue, const char *tail)
        {
            std::string shader = std::string(R"(
enable f16;

struct Inputs {
    choose: u32,
    gate_a: u32,
    gate_b: u32,
    pad: u32,
    a: vec2<f32>,
    b: vec2<f32>,
}

struct Outputs {
    arithmetic_a: vec2<f16>,
    arithmetic_b: vec2<f16>,
    mask_a: vec2<u32>,
    mask_b: vec2<u32>,
    result: u32,
}

@group(0) @binding(0) var<storage, read> inputs: Inputs;
@group(0) @binding(1) var<storage, read_write> outputs: Outputs;

@compute @workgroup_size(1)
fn main(@builtin(global_invocation_id) id: vec3<u32>) {
    var carried: )") + carriedType + R"(;
    if (inputs.choose != 0u) {
        let v = vec2<f16>(1.5h, f16(inputs.a.x + f32(id.x))) +
                vec2<f16>(-1.5h, f16(inputs.a.y + f32(id.y)));
        let c = v < vec2<f16>(0.0h, 2.0h);
        outputs.arithmetic_a = v;
        outputs.mask_a = select(vec2<u32>(0u), vec2<u32>(1u), c);
        if (inputs.gate_a + id.x < 10u) {
            return;
        }
        carried = )" + carriedValue + R"(;
    } else {
        let v = vec2<f16>(2.5h, f16(inputs.b.x + f32(id.y))) -
                vec2<f16>(2.5h, f16(inputs.b.y + f32(id.z)));
        let c = v > vec2<f16>(0.0h, 3.0h);
        outputs.arithmetic_b = v;
        outputs.mask_b = select(vec2<u32>(0u), vec2<u32>(1u), c);
        if (inputs.gate_b + id.z < 20u) {
            return;
        }
        carried = )" + carriedValue + R"(;
    }
)" + tail + R"(
}
)";

            // choose, gate_a, gate_b, pad as u32, then a and b as vec2<f32>
            std::vector<uint32_t> inputs = { 1u, 10u, 0u, 0u };
            for (uint32_t word : floats({ 0.5f, 0.5f, 0.0f, 0.0f }))
            {
                inputs.push_back(word);
            }

            return {
                name,
                "CVE-2026-153134",
                { "vulkan_guard_control_flow_conditions" },
                true,
                true,
                shader,
                {
                    { 0, wgpu::BufferUsage::Storage, inputs, false },
                    { 1, kStorageOut, std::vector<uint32_t>(8, 0u), true }
                },
                // mask_a, mask_b and result
                { { 8, false, { 0, 1, 0, 0, 0 }, 0, false } }
            };
        }
    }

    std::vector<Case> makeCases(bool hasF16)
    {
        std::vector<Case> cases;

        // ShaderMatrixLowering.cpp, TransposeTimesTranspose (crbug 591811902)
        cases.push_back({
            "matrix",
            "CVE-2026-153232",
            { "vulkan_disguise_transpose_matrix_multiply" },
            true,
            false,
            R"(
@group(0) @binding(0) var<storage> A: mat2x3f;
@group(0) @binding(1) var<storage> B: mat2x2f;
@group(0) @binding(2) var<storage, read_write> Result: mat3x2f;

@compute @workgroup_size(1)
fn main() {
    Result = transpose(B) * transpose(A);
}
)",
            {
                // mat2x3f columns have a 16-byte stride, so every column is padded with a 0
                { 0, wgpu::BufferUsage::Storage, floats({ 1, 2, 3, 0, 4, 5, 6, 0 }), false },
                { 1, wgpu::BufferUsage::Storage, floats({ 10, 20, 30, 40 }), false },
                { 2, kStorageOut, std::vector<uint32_t>(6, 0u), true }
            },
            { { 0, true, { 90, 190, 120, 260, 150, 330 }, 0, false } }
        });

        // PolyfillBuiltinSimpleTests.cpp, Pow (crbug 592333142)
        cases.push_back({
            "pow",
            "CVE-2026-153241",
            { "polyfill_pow" },
            true,
            false,
            R"(
@group(0) @binding(0) var<storage, read> input : array<vec4f, 2>;
@group(0) @binding(1) var<storage, read_write> output : vec4f;

@compute @workgroup_size(1) fn main() {
    output = pow(input[0], input[1]);
}
)",
            {
                // x = (2, 3, 4, 0), y = (3, 2, -1, 2)
                { 0, wgpu::BufferUsage::Storage, floats({ 2, 3, 4, 0, 3, 2, -1, 2 }), false },
                { 1, kStorageOut, std::vector<uint32_t>(4, 0u), true }
            },
            {
                { 0, true, { 8, 9, 0.25 }, 1e-3, false },
                { 12, true, { 0 }, 1e-3, true }
            }
        });

        // ShaderTests.cpp, PowZeroStepConstantFolding (crbug 592333142): only has to compile and run
        cases.push_back({
            "pow-zero-step",
            "CVE-2026-153241",
            { "polyfill_pow" },
            true,
            false,
            R"(
@compute @workgroup_size(1)
fn main() {
    let zero = 0i;
    let p = pow(f32(zero), f32(zero));
    let q = pow(f32(zero), 2.0);
    let m = step(p, q);
}
)",
            {},
            {}
        });

        // ShaderTests.cpp, the four F16VectorCompareZero* tests (crbug 589368929)
        cases.push_back(maliCase("mali-bool-phi", "bool", "c.x", R"(
    if (carried) {
        outputs.result = 65521u;
    })"));
        cases.push_back(maliCase("mali-bool-phi-negated", "bool", "c.x", R"(
    if (!carried) {
        return;
    }
    outputs.result = 65521u;)"));
        cases.push_back(maliCase("mali-u32-phi", "u32", "u32(c.x)", R"(
    if (carried != 0u) {
        outputs.result = 65521u;
    })"));
        cases.push_back(maliCase("mali-u32-phi-switch", "u32", "u32(c.x)", R"(
    switch (carried) {
        case 0u: {}
        default: {
            outputs.result = 65521u;
        }
    })"));

        // ShaderTests.cpp, PrivateStructWithNullMatrixInitializer (crbug 591192563)
        cases.push_back({
            "powervr-private-struct",
            "CVE-2026-153324",
            { "vulkan_fork_explicit_layout_matrix_structs" },
            true,
            false,
            R"(
struct In {
    a : f32,
    m : mat3x3f,
    v : vec3f,
}

@group(0) @binding(0) var<storage, read_write> si : array<In>;
var<private> P : In = In(1.0, mat3x3f(), vec3f(42.0));

@compute @workgroup_size(1)
fn main(@builtin(workgroup_id) g : vec3u) {
    si[g.x] = P;
}
)",
            {
                { 0, kStorageOut, floats({ -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1 }), true }
            },
            {
                // a, the three columns of m, and v
                { 0, true, { 1 }, 0, false },
                { 16, true, { 0, 0, 0 }, 0, false },
                { 32, true, { 0, 0, 0 }, 0, false },
                { 48, true, { 0, 0, 0 }, 0, false },
                { 64, true, { 42, 42, 42 }, 0, false }
            }
        });

        // ShaderTests.cpp, ConstantStoreToStructArrayInUnreachableBranch (crbug 591582668):
        // the workaround is the toggle forced off on AMD Mesa, so "on" is the optimisation that the bug is in
        cases.push_back({
            "radv-range-analysis",
            "CVE-2026-153297",
            { "enable_integer_range_analysis_in_robustness" },
            false,
            false,
            R"(
struct S {
    a : vec3f,
    v : array<vec4f, 64>,
    b : f32,
}
struct U {
    k : u32,
}
@group(0) @binding(0) var<uniform> u : U;
@group(0) @binding(1) var<storage, read_write> o : vec4f;

@compute @workgroup_size(1)
fn main() {
    for (var i = 0u; i < 64u; i++) {
        if (i == 64u) {
            var s : S;
            s.v[i] = bitcast<vec4f>(vec4u(0x41414141u));
            o = s.v[u.k];
        }
    }
}
)",
            {
                { 0, wgpu::BufferUsage::Uniform, std::vector<uint32_t>(4, 0u), false },
                { 1, kStorageOut, floats({ 1, 2, 3, 4 }), true }
            },
            // the branch is unreachable, so the output keeps its initial values
            { { 0, true, { 1, 2, 3, 4 }, 0, false } }
        });

        // PolyfillBuiltinSimpleTests.cpp, PolyfillFloatUnary (crbug 448294721)
        {
            std::string shader = R"(
@group(0) @binding(0) var<storage, read> in_f32 : array<f32, 4>;
@group(0) @binding(1) var<storage, read_write> out_f32 : array<f32, 8>;

@compute @workgroup_size(1)
fn main() {
    out_f32[0] = abs(in_f32[0]);
    out_f32[1] = -in_f32[1];
    out_f32[2] = length(in_f32[2]);
    out_f32[3] = distance(in_f32[3], 2.0);
)";
            std::vector<double> expected = { 1.5, -2, 2.5, 1, 0, 0, 0, 0 };
            if (hasF16)
            {
                shader = "enable f16;\n" + shader + R"(
    out_f32[4] = f32(abs(f16(in_f32[0])));
    out_f32[5] = f32(-f16(in_f32[1]));
    out_f32[6] = f32(length(f16(in_f32[2])));
    out_f32[7] = f32(distance(f16(in_f32[3]), 2.0h));
)";
                expected = { 1.5, -2, 2.5, 1, 1.5, -2, 2.5, 1 };
            }
            shader += "}\n";

            cases.push_back({
                "amd-float-unary",
                "CVE-2025-14765",
                { "spirv_polyfill_float_negation", "spirv_polyfill_float_abs" },
                true,
                false,
                shader,
                {
                    { 0, wgpu::BufferUsage::Storage, floats({ -1.5f, 2, -2.5f, 1 }), false },
                    { 1, kStorageOut, std::vector<uint32_t>(8, 0u), true }
                },
                { { 0, true, expected, 0, false } }
            });
        }

        return cases;
    }
}
