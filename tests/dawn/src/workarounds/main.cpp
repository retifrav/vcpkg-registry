// A consumer of the installed dawn port that runs one of the cases of cases.cpp - upstream's
// regression tests of driver workarounds - with the toggles of its workaround in one mode:
//
//     dawn-workaround-tests <case> <default|on|off> [one more toggle to enable, such as dump_shaders]
//     dawn-workaround-tests --list
//     dawn-workaround-tests --adapters
//
// The Vulkan driver is chosen with the VK_DRIVER_FILES environment variable, and a case runs only
// when there is exactly one Vulkan adapter. It is one case per process, as a driver crash ends
// the process. run-workaround-tests.py runs all of them on the given drivers, see README.md.
//
// Exit codes: 0 - passed or skipped, 1 - failed, 2 - wrong arguments, 3 - not exactly one Vulkan
// adapter, 4 - no device, 5 - timeout waiting for the GPU.

#include "cases.h"

#include <dawn/dawn_proc.h>
#include <dawn/native/DawnNative.h>
#include <webgpu/webgpu_cpp.h>

#include <chrono>
#include <cmath>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
#include <execinfo.h>
#include <unistd.h>
#define DAWN_TEST_CRASH_BACKTRACE 1
#endif

namespace
{
    std::vector<std::string> gErrors;

#ifdef DAWN_TEST_CRASH_BACKTRACE
    // prints the library and offset of every frame, which is what is there to see of a driver crash
    // without gdb, and lets the signal end the process as it would have
    void crashHandler(int signalNumber)
    {
        char message[32];
        int length = std::snprintf(message, sizeof(message), "CRASH signal %d\n", signalNumber);
        write(STDOUT_FILENO, message, length);
        void *frames[64];
        int count = backtrace(frames, 64);
        backtrace_symbols_fd(frames, count, STDOUT_FILENO);
        std::signal(signalNumber, SIG_DFL);
        std::raise(signalNumber);
    }
#endif

    std::string str(wgpu::StringView view)
    {
        return view.data ? std::string(view.data, view.length == WGPU_STRLEN ? std::strlen(view.data) : view.length) : std::string();
    }

    const char *adapterTypeName(wgpu::AdapterType type)
    {
        switch (type)
        {
            case wgpu::AdapterType::DiscreteGPU:
                return "discrete-gpu";
            case wgpu::AdapterType::IntegratedGPU:
                return "integrated-gpu";
            case wgpu::AdapterType::CPU:
                return "cpu";
            default:
                return "unknown";
        }
    }

    std::string join(const std::vector<std::string> &values, const char *separator)
    {
        std::string result;
        for (const std::string &value : values)
        {
            result += (result.empty() ? "" : separator) + value;
        }
        return result;
    }

    // waits for a flag that a callback sets, processing the events of the instance (lavapipe is slow)
    bool waitFor(WGPUInstance instance, const bool &done, double seconds)
    {
        auto deadline = std::chrono::steady_clock::now() + std::chrono::duration<double>(seconds);
        while (!done && std::chrono::steady_clock::now() < deadline)
        {
            wgpuInstanceProcessEvents(instance);
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        return done;
    }

    void printAdapter(const wgpu::Adapter &adapter)
    {
        wgpu::AdapterInfo info = {};
        adapter.GetInfo(&info);
        std::printf(
            "adapter: %s / %s (%s), vendor 0x%x, device 0x%x, type %s, f16 %s\n",
            str(info.vendor).c_str(),
            str(info.device).c_str(),
            str(info.description).c_str(),
            info.vendorID,
            info.deviceID,
            adapterTypeName(info.adapterType),
            adapter.HasFeature(wgpu::FeatureName::ShaderF16) ? "yes" : "no"
        );
    }

    int usage(const char *program)
    {
        std::printf("usage: %s <case> <default|on|off> [extra toggle]\n       %s --list\n       %s --adapters\n", program, program, program);
        return 2;
    }
}

int main(int argc, char **argv)
{
    // a crash loses the buffered output, which is the part that shows how far the case got
    std::setvbuf(stdout, nullptr, _IONBF, 0);
#ifdef DAWN_TEST_CRASH_BACKTRACE
    for (int signalNumber : { SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT })
    {
        std::signal(signalNumber, crashHandler);
    }
#endif

    if (argc < 2)
    {
        return usage(argv[0]);
    }
    const std::string command = argv[1];

    if (command == "--list")
    {
        for (const dawntest::Case &c : dawntest::makeCases(true))
        {
            std::printf(
                "case: %s, %s, toggles %s, workaround %s\n",
                c.name.c_str(),
                c.cve.c_str(),
                join(c.toggles, ",").c_str(),
                c.workaroundIsOn ? "on" : "off"
            );
        }
        return 0;
    }

    dawnProcSetProcs(&dawn::native::GetProcs());

    dawn::native::DawnInstanceDescriptor dawnInstanceDesc;
    dawnInstanceDesc.SetLoggingCallback([](wgpu::LoggingType type, wgpu::StringView message) {
        std::printf("instance log %d: %s\n", static_cast<int>(type), str(message).c_str());
    });
    wgpu::InstanceDescriptor instanceDesc = {};
    instanceDesc.nextInChain = &dawnInstanceDesc;
    dawn::native::Instance instance(&instanceDesc);

    wgpu::RequestAdapterOptions adapterOptions = {};
    adapterOptions.backendType = wgpu::BackendType::Vulkan;
    std::vector<dawn::native::Adapter> adapters = instance.EnumerateAdapters(&adapterOptions);

    if (command == "--adapters")
    {
        for (const dawn::native::Adapter &adapter : adapters)
        {
            printAdapter(wgpu::Adapter(adapter.Get()));
        }
        return 0;
    }

    if (argc != 3 && argc != 4)
    {
        return usage(argv[0]);
    }
    const std::string mode = argv[2];
    if (mode != "default" && mode != "on" && mode != "off")
    {
        return usage(argv[0]);
    }

    if (adapters.size() != 1)
    {
        std::printf("ERROR: %zu Vulkan adapters, set VK_DRIVER_FILES to the driver to use\n", adapters.size());
        return 3;
    }
    wgpu::Adapter adapter(adapters[0].Get());
    printAdapter(adapter);
    const bool hasF16 = adapter.HasFeature(wgpu::FeatureName::ShaderF16);

    const std::vector<dawntest::Case> cases = dawntest::makeCases(hasF16);
    const dawntest::Case *selected = nullptr;
    for (const dawntest::Case &candidate : cases)
    {
        if (candidate.name == command)
        {
            selected = &candidate;
        }
    }
    if (selected == nullptr)
    {
        std::printf("ERROR: no case %s, see --list\n", command.c_str());
        return 2;
    }
    const dawntest::Case &c = *selected;
    std::printf(
        "case: %s, %s, toggles %s, workaround %s\n",
        c.name.c_str(),
        c.cve.c_str(),
        join(c.toggles, ",").c_str(),
        c.workaroundIsOn ? "on" : "off"
    );

    // a toggle that the version does not know is ignored without a message, so tell it here
    std::vector<std::string> known;
    for (const std::string &toggle : c.toggles)
    {
        known.push_back(toggle + (instance.GetToggleInfo(toggle.c_str()) ? "=known" : "=unknown"));
    }
    std::printf("toggle info: %s\n", join(known, " ").c_str());

    if (c.needsF16 && !hasF16)
    {
        std::printf("RESULT %s %s: SKIP (no shader-f16)\n", c.name.c_str(), mode.c_str());
        return 0;
    }

    std::vector<const char *> enabled;
    std::vector<const char *> disabled;
    for (const std::string &toggle : c.toggles)
    {
        if (mode == "on")
        {
            enabled.push_back(toggle.c_str());
        }
        else if (mode == "off")
        {
            disabled.push_back(toggle.c_str());
        }
    }
    if (argc == 4)
    {
        enabled.push_back(argv[3]);
    }
    wgpu::DawnTogglesDescriptor togglesDesc = {};
    togglesDesc.enabledToggles = enabled.data();
    togglesDesc.enabledToggleCount = enabled.size();
    togglesDesc.disabledToggles = disabled.data();
    togglesDesc.disabledToggleCount = disabled.size();

    // upstream's tests request shader-f16 when the adapter has it, and one case needs it
    wgpu::DeviceDescriptor deviceDesc = {};
    deviceDesc.nextInChain = &togglesDesc;
    const wgpu::FeatureName f16Feature = wgpu::FeatureName::ShaderF16;
    if (hasF16)
    {
        deviceDesc.requiredFeatureCount = 1;
        deviceDesc.requiredFeatures = &f16Feature;
    }
    deviceDesc.SetUncapturedErrorCallback([](const wgpu::Device &, wgpu::ErrorType type, wgpu::StringView message) {
        gErrors.push_back("error " + std::to_string(static_cast<int>(type)) + ": " + str(message));
        std::printf("uncaptured error %d: %s\n", static_cast<int>(type), str(message).c_str());
    });
    deviceDesc.SetDeviceLostCallback(
        wgpu::CallbackMode::AllowSpontaneous,
        [](const wgpu::Device &, wgpu::DeviceLostReason reason, wgpu::StringView message) {
            if (reason != wgpu::DeviceLostReason::Destroyed)
            {
                gErrors.push_back("device lost: " + str(message));
                std::printf("device lost %d: %s\n", static_cast<int>(reason), str(message).c_str());
            }
        }
    );

    // an adapter creates one device only, which is enough for one case per process
    WGPUDevice rawDevice = adapters[0].CreateDevice(&deviceDesc);
    if (rawDevice == nullptr)
    {
        std::printf("RESULT %s %s: ERROR (no device)\n", c.name.c_str(), mode.c_str());
        return 4;
    }
    wgpu::Device device = wgpu::Device::Acquire(rawDevice);
    device.SetLoggingCallback([](wgpu::LoggingType type, wgpu::StringView message) {
        std::printf("device log %d: %s\n", static_cast<int>(type), str(message).c_str());
    });

    // the toggles of the case as the device uses them
    const std::vector<const char *> used = dawn::native::GetTogglesUsed(device.Get());
    bool togglesOn = true;
    std::vector<std::string> toggleStates;
    for (const std::string &toggle : c.toggles)
    {
        bool isUsed = false;
        for (const char *name : used)
        {
            isUsed = isUsed || toggle == name;
        }
        togglesOn = togglesOn && isUsed;
        toggleStates.push_back(toggle + (isUsed ? "=on" : "=off"));
    }
    const std::string toggleState = join(toggleStates, " ");

    wgpu::ShaderSourceWGSL wgsl = {};
    wgsl.code = c.shader.c_str();
    wgpu::ShaderModuleDescriptor moduleDesc = {};
    moduleDesc.nextInChain = &wgsl;
    wgpu::ShaderModule module = device.CreateShaderModule(&moduleDesc);

    wgpu::ComputePipelineDescriptor pipelineDesc = {};
    pipelineDesc.compute.module = module;
    pipelineDesc.compute.entryPoint = "main";
    wgpu::ComputePipeline pipeline = device.CreateComputePipeline(&pipelineDesc);

    wgpu::Queue queue = device.GetQueue();
    std::vector<wgpu::Buffer> buffers;
    std::vector<wgpu::BindGroupEntry> entries;
    wgpu::Buffer output;
    uint64_t outputSize = 0;
    for (const dawntest::BufferSpec &spec : c.buffers)
    {
        wgpu::BufferDescriptor bufferDesc = {};
        bufferDesc.size = spec.data.size() * sizeof(uint32_t);
        bufferDesc.usage = spec.usage | wgpu::BufferUsage::CopyDst;
        wgpu::Buffer buffer = device.CreateBuffer(&bufferDesc);
        queue.WriteBuffer(buffer, 0, spec.data.data(), bufferDesc.size);
        buffers.push_back(buffer);
        wgpu::BindGroupEntry entry = {};
        entry.binding = spec.binding;
        entry.buffer = buffer;
        entry.size = bufferDesc.size;
        entries.push_back(entry);
        if (spec.isOutput)
        {
            output = buffer;
            outputSize = bufferDesc.size;
        }
    }

    wgpu::CommandEncoder encoder = device.CreateCommandEncoder();
    wgpu::ComputePassEncoder pass = encoder.BeginComputePass();
    pass.SetPipeline(pipeline);
    if (!entries.empty())
    {
        wgpu::BindGroupDescriptor bindGroupDesc = {};
        bindGroupDesc.layout = pipeline.GetBindGroupLayout(0);
        bindGroupDesc.entryCount = entries.size();
        bindGroupDesc.entries = entries.data();
        pass.SetBindGroup(0, device.CreateBindGroup(&bindGroupDesc));
    }
    pass.DispatchWorkgroups(1);
    pass.End();
    wgpu::Buffer readback;
    if (output)
    {
        wgpu::BufferDescriptor readbackDesc = {};
        readbackDesc.size = outputSize;
        readbackDesc.usage = wgpu::BufferUsage::MapRead | wgpu::BufferUsage::CopyDst;
        readback = device.CreateBuffer(&readbackDesc);
        encoder.CopyBufferToBuffer(output, 0, readback, 0, outputSize);
    }
    wgpu::CommandBuffer commands = encoder.Finish();
    queue.Submit(1, &commands);

    // a case without an output only has to get through, so it waits for the queue instead
    bool done = false;
    bool succeeded = false;
    if (readback)
    {
        readback.MapAsync(
            wgpu::MapMode::Read,
            0,
            outputSize,
            wgpu::CallbackMode::AllowProcessEvents,
            [&](wgpu::MapAsyncStatus status, wgpu::StringView message) {
                succeeded = status == wgpu::MapAsyncStatus::Success;
                if (!succeeded)
                {
                    std::printf("map failed: %s\n", str(message).c_str());
                }
                done = true;
            }
        );
    }
    else
    {
        queue.OnSubmittedWorkDone(
            wgpu::CallbackMode::AllowProcessEvents,
            [&](wgpu::QueueWorkDoneStatus status, wgpu::StringView) {
                succeeded = status == wgpu::QueueWorkDoneStatus::Success;
                done = true;
            }
        );
    }
    if (!waitFor(instance.Get(), done, 60.0))
    {
        std::printf("RESULT %s %s: %s -> ERROR (timeout)\n", c.name.c_str(), mode.c_str(), toggleState.c_str());
        return 5;
    }

    bool passed = succeeded && gErrors.empty();
    std::string values;
    if (readback && succeeded)
    {
        const uint8_t *bytes = static_cast<const uint8_t *>(readback.GetConstMappedRange(0, outputSize));
        for (const dawntest::Check &check : c.checks)
        {
            values += " @" + std::to_string(check.offset) + "[";
            for (size_t i = 0; i < check.values.size(); ++i)
            {
                double actual;
                if (check.isFloat)
                {
                    float value;
                    std::memcpy(&value, bytes + check.offset + 4 * i, 4);
                    actual = value;
                }
                else
                {
                    uint32_t value;
                    std::memcpy(&value, bytes + check.offset + 4 * i, 4);
                    actual = value;
                }
                char text[32];
                std::snprintf(text, sizeof(text), "%s%g", i ? " " : "", actual);
                values += text;
                const bool checked = !check.onlyWhenTogglesOn || togglesOn;
                if (checked && !(std::fabs(actual - check.values[i]) <= check.tolerance))
                {
                    passed = false;
                    values += "!";
                }
            }
            values += "]";
        }
        readback.Unmap();
    }

    const std::string error = gErrors.empty() ? "" : " (" + gErrors.front() + ")";
    std::printf(
        "RESULT %s %s: %s -> %s%s%s\n",
        c.name.c_str(),
        mode.c_str(),
        toggleState.c_str(),
        passed ? "PASS" : "FAIL",
        values.c_str(),
        error.c_str()
    );
    return passed ? 0 : 1;
}
