#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace dawntest
{
    // a buffer of a case, bound in group 0
    struct BufferSpec
    {
        uint32_t binding;
        wgpu::BufferUsage usage;
        // the initial contents as 32-bit words, floats bit-cast
        std::vector<uint32_t> data;
        // whether this is the buffer that is read back and checked
        bool isOutput;
    };

    // values that the output buffer has to hold, starting at a byte offset
    struct Check
    {
        uint32_t offset;
        bool isFloat;
        std::vector<double> values;
        double tolerance;
        // checked only when the toggles of the case are on, as upstream does for `pow(0, 2)`,
        // which is indeterminate unless polyfilled
        bool onlyWhenTogglesOn;
    };

    // one of upstream's regression tests of a driver workaround
    struct Case
    {
        std::string name;
        std::string cve;
        // the toggles of the workaround
        std::vector<std::string> toggles;
        // whether the workaround is the toggles turned on (most of them) or turned off
        // (the integer range analysis, which the fix of CVE-2026-153297 forces off on AMD Mesa)
        bool workaroundIsOn;
        // the case is skipped on a device without shader-f16
        bool needsF16;
        std::string shader;
        std::vector<BufferSpec> buffers;
        std::vector<Check> checks;
    };

    // the shader of one case depends on whether the device has shader-f16, as in upstream's test
    std::vector<Case> makeCases(bool hasF16);
}
