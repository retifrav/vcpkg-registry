// Smoke test of the Dawn/tint package, every stage fails with its own exit code:
//
// 1. A compute shader is assembled from SPIR-V text with SPIRV-Tools and validated;
// 2. tint converts it to WGSL (spv-reader and wgsl-writer, the default features);
// 3. Every other tint writer that the package was built with generates its language
//    from the same shader, which covers the optional writer features
//    that Dawn does not use on this platform (and tint::GenerateBindings()
//    from tint_api_helpers, which makes the bindings for most of them);
// 4. Unless Dawn was not built (the `skip-building-dawn` feature and WebAssembly),
//    on every adapter that Dawn finds (the Null one is required, others are a bonus)
//    a device is created, shader modules from both WGSL and SPIR-V,
//    and a compute pipeline from each of them, which makes Dawn call
//    the tint writer of that adapter's backend.

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include <spirv-tools/libspirv.hpp>
#include <tint/tint.h>
// tint/tint.h only forward-declares the IR module, see the port's usage
#include <tint/lang/core/ir/module.h>
#include <tint/api/helpers/generate_bindings.h>

#ifdef TEST_DAWN
#include <dawn/dawn_proc.h>
#include <dawn/native/DawnNative.h>
#include <webgpu/webgpu_cpp.h>
#endif

#if !TINT_BUILD_SPV_READER || !TINT_BUILD_WGSL_WRITER
#error "This test needs tint with the spv-reader and wgsl-writer features"
#endif

namespace
{
    enum ExitCode : int
    {
        Success = 0,
        SpirvAssembly = 1,
        TintSpirvReader = 2,
        TintWgslWriter = 3,
        TintOtherWriter = 4,
        DawnNoNullAdapter = 5,
        DawnDevice = 6,
        DawnShaderModuleWgsl = 7,
        DawnShaderModuleSpirv = 8,
        DawnComputePipeline = 9
    };

    // doubles every element of a storage buffer, one invocation per element
    const char *spirvAssembly = R"(
               OpCapability Shader
               OpMemoryModel Logical GLSL450
               OpEntryPoint GLCompute %main "main" %gid
               OpExecutionMode %main LocalSize 64 1 1
               OpDecorate %gid BuiltIn GlobalInvocationId
               OpDecorate %rta ArrayStride 4
               OpMemberDecorate %buf 0 Offset 0
               OpDecorate %buf Block
               OpDecorate %data DescriptorSet 0
               OpDecorate %data Binding 0
       %void = OpTypeVoid
         %fn = OpTypeFunction %void
       %uint = OpTypeInt 32 0
        %int = OpTypeInt 32 1
      %float = OpTypeFloat 32
     %v3uint = OpTypeVector %uint 3
  %ptr_in_v3 = OpTypePointer Input %v3uint
        %gid = OpVariable %ptr_in_v3 Input
        %rta = OpTypeRuntimeArray %float
        %buf = OpTypeStruct %rta
     %ptr_sb = OpTypePointer StorageBuffer %buf
       %data = OpVariable %ptr_sb StorageBuffer
   %ptr_sb_f = OpTypePointer StorageBuffer %float
      %int_0 = OpConstant %int 0
    %float_2 = OpConstant %float 2
       %main = OpFunction %void None %fn
      %entry = OpLabel
          %g = OpLoad %v3uint %gid
          %x = OpCompositeExtract %uint %g 0
          %p = OpAccessChain %ptr_sb_f %data %int_0 %x
          %v = OpLoad %float %p
          %r = OpFMul %float %v %float_2
               OpStore %p %r
               OpReturn
               OpFunctionEnd
)";

    const char *entryPointName = "main";

    // the writers run transforms on the IR module, so each one gets its own
    tint::Result<tint::core::ir::Module> readIR(const std::vector<uint32_t> &spirv)
    {
        return tint::spirv::reader::ReadIR(spirv);
    }

    // the GLSL writer has its own tint::glsl::writer::GenerateBindings(), which the package does not install,
    // so for GLSL the one storage buffer of the shader keeps its binding point
    [[maybe_unused]] tint::Bindings glslBindings()
    {
        tint::Bindings bindings{};
        const tint::BindingPoint bindingPoint{ .group = 0, .binding = 0 };
        bindings.storage.emplace(bindingPoint, bindingPoint);
        return bindings;
    }

    // runs one of tint's writers on a fresh IR module and prints the size of what it generated
    template <typename Generate>
    bool runWriter(const char *language, const std::vector<uint32_t> &spirv, Generate generate)
    {
        auto ir = readIR(spirv);
        if (ir != tint::Success)
        {
            std::fprintf(stderr, "[ERROR] tint SPIR-V reader (for %s): %s\n", language, ir.Failure().reason.c_str());
            return false;
        }
        std::string error;
        const size_t size = generate(ir.Get(), error);
        if (!error.empty())
        {
            std::fprintf(stderr, "[ERROR] tint %s writer: %s\n", language, error.c_str());
            return false;
        }
        std::printf("    - %s: %zu bytes\n", language, size);
        return true;
    }

#ifdef TEST_DAWN
    // pushes error scopes, runs the operation, pops the scopes and reports what was caught
    template <typename Operation>
    bool withoutErrors(
        const wgpu::Instance &instance,
        const wgpu::Device &device,
        const char *what,
        Operation operation
    )
    {
        device.PushErrorScope(wgpu::ErrorFilter::Validation);
        device.PushErrorScope(wgpu::ErrorFilter::Internal);
        device.PushErrorScope(wgpu::ErrorFilter::OutOfMemory);
        const bool created = operation();
        bool failed = false;
        for (int i = 0; i < 3; ++i)
        {
            device.PopErrorScope(
                wgpu::CallbackMode::AllowProcessEvents,
                [&failed, what](wgpu::PopErrorScopeStatus status, wgpu::ErrorType type, wgpu::StringView message)
                {
                    if (status != wgpu::PopErrorScopeStatus::Success || type != wgpu::ErrorType::NoError)
                    {
                        failed = true;
                        std::fprintf(stderr, "[ERROR] %s: %.*s\n", what, static_cast<int>(message.length), message.data);
                    }
                }
            );
        }
        instance.ProcessEvents();
        return created && !failed;
    }

    int testDawn(const std::vector<uint32_t> &spirv, const std::string &wgsl)
    {
        dawnProcSetProcs(&dawn::native::GetProcs());

        // without this instance feature shader modules cannot be created from SPIR-V
        const wgpu::InstanceFeatureName instanceFeatures[] = { wgpu::InstanceFeatureName::ShaderSourceSPIRV };
        wgpu::InstanceDescriptor instanceDescriptor{};
        instanceDescriptor.requiredFeatureCount = 1;
        instanceDescriptor.requiredFeatures = instanceFeatures;
        dawn::native::Instance nativeInstance(&instanceDescriptor);
        const wgpu::Instance instance(nativeInstance.Get());

        auto adapters = nativeInstance.EnumerateAdapters();
        std::printf("Dawn adapters: %zu\n", adapters.size());
        bool nullAdapterFound = false;
        for (auto &adapter : adapters)
        {
            wgpu::AdapterInfo info{};
            wgpu::Adapter(adapter.Get()).GetInfo(&info);
            std::printf("    - %.*s (backend type %d)\n",
                static_cast<int>(info.device.length), info.device.data,
                static_cast<int>(info.backendType)
            );
            nullAdapterFound = nullAdapterFound || info.backendType == wgpu::BackendType::Null;

            wgpu::DeviceDescriptor deviceDescriptor{};
            deviceDescriptor.SetDeviceLostCallback(
                wgpu::CallbackMode::AllowSpontaneous,
                [](const wgpu::Device &, wgpu::DeviceLostReason reason, wgpu::StringView message)
                {
                    if (reason != wgpu::DeviceLostReason::Destroyed && reason != wgpu::DeviceLostReason::CallbackCancelled)
                    {
                        std::fprintf(stderr, "[ERROR] device lost: %.*s\n", static_cast<int>(message.length), message.data);
                    }
                }
            );
            deviceDescriptor.SetUncapturedErrorCallback(
                [](const wgpu::Device &, wgpu::ErrorType, wgpu::StringView message)
                {
                    std::fprintf(stderr, "[ERROR] uncaptured: %.*s\n", static_cast<int>(message.length), message.data);
                }
            );
            const wgpu::Device device = wgpu::Device::Acquire(adapter.CreateDevice(&deviceDescriptor));
            if (!device)
            {
                std::fprintf(stderr, "[ERROR] could not create a device\n");
                return ExitCode::DawnDevice;
            }

            wgpu::ShaderModule moduleFromWgsl;
            if (!withoutErrors(instance, device, "shader module from WGSL",
                [&]()
                {
                    wgpu::ShaderSourceWGSL source{};
                    source.code = wgsl.c_str();
                    wgpu::ShaderModuleDescriptor descriptor{};
                    descriptor.nextInChain = &source;
                    moduleFromWgsl = device.CreateShaderModule(&descriptor);
                    return static_cast<bool>(moduleFromWgsl);
                }
            ))
            {
                return ExitCode::DawnShaderModuleWgsl;
            }

            // goes through tint's spv-reader and wgsl-writer inside Dawn
            wgpu::ShaderModule moduleFromSpirv;
            if (!withoutErrors(instance, device, "shader module from SPIR-V",
                [&]()
                {
                    wgpu::ShaderSourceSPIRV source{};
                    source.codeSize = static_cast<uint32_t>(spirv.size());
                    source.code = spirv.data();
                    wgpu::ShaderModuleDescriptor descriptor{};
                    descriptor.nextInChain = &source;
                    moduleFromSpirv = device.CreateShaderModule(&descriptor);
                    return static_cast<bool>(moduleFromSpirv);
                }
            ))
            {
                return ExitCode::DawnShaderModuleSpirv;
            }

            for (const auto &shaderModule : { moduleFromWgsl, moduleFromSpirv })
            {
                if (!withoutErrors(instance, device, "compute pipeline",
                    [&]()
                    {
                        wgpu::ComputePipelineDescriptor descriptor{};
                        descriptor.compute.module = shaderModule;
                        descriptor.compute.entryPoint = entryPointName;
                        return static_cast<bool>(device.CreateComputePipeline(&descriptor));
                    }
                ))
                {
                    return ExitCode::DawnComputePipeline;
                }
            }
            std::printf("      created shader modules from WGSL and SPIR-V and compute pipelines from both\n");
        }
        if (!nullAdapterFound)
        {
            std::fprintf(stderr, "[ERROR] Dawn found no Null adapter\n");
            return ExitCode::DawnNoNullAdapter;
        }
        return ExitCode::Success;
    }
#endif
}

int main()
{
    // 1. SPIR-V
    spvtools::SpirvTools spirvTools(SPV_ENV_VULKAN_1_1);
    spirvTools.SetMessageConsumer(
        [](spv_message_level_t, const char *, const spv_position_t &, const char *message)
        {
            std::fprintf(stderr, "SPIRV-Tools: %s\n", message);
        }
    );
    std::vector<uint32_t> spirv;
    if (!spirvTools.Assemble(spirvAssembly, &spirv) || !spirvTools.Validate(spirv))
    {
        std::fprintf(stderr, "[ERROR] could not assemble or validate the SPIR-V shader\n");
        return ExitCode::SpirvAssembly;
    }
    std::printf("SPIR-V shader: %zu words\n", spirv.size());

    tint::Initialize();

    // 2. SPIR-V to WGSL
    auto ir = readIR(spirv);
    if (ir != tint::Success)
    {
        std::fprintf(stderr, "[ERROR] tint SPIR-V reader: %s\n", ir.Failure().reason.c_str());
        return ExitCode::TintSpirvReader;
    }
    auto program = tint::wgsl::writer::ProgramFromIR(ir.Get(), {});
    if (program != tint::Success)
    {
        std::fprintf(stderr, "[ERROR] tint IR to WGSL program: %s\n", program.Failure().reason.c_str());
        return ExitCode::TintWgslWriter;
    }
    auto wgsl = tint::wgsl::writer::Generate(program.Get(), {});
    if (wgsl != tint::Success)
    {
        std::fprintf(stderr, "[ERROR] tint WGSL writer: %s\n", wgsl.Failure().reason.c_str());
        return ExitCode::TintWgslWriter;
    }
    std::printf("WGSL from tint:\n%s\n", wgsl->wgsl.c_str());

    // 3. the other writers
    std::printf("Other tint writers:\n");
    int writersRun = 0;
#if TINT_BUILD_SPV_WRITER
    ++writersRun;
    if (!runWriter("SPIR-V", spirv,
        [&spirvTools](tint::core::ir::Module &module, std::string &error) -> size_t
        {
            tint::spirv::writer::Options options{};
            options.entry_point_name = entryPointName;
            options.bindings = tint::GenerateBindings(module, entryPointName, false, false);
            auto result = tint::spirv::writer::Generate(module, options);
            if (result != tint::Success)
            {
                error = result.Failure().reason;
                return 0;
            }
            // what tint generated has to be valid SPIR-V as well
            if (!spirvTools.Validate(result->spirv))
            {
                error = "the generated SPIR-V does not validate";
                return 0;
            }
            return result->spirv.size() * sizeof(uint32_t);
        }
    ))
    {
        return ExitCode::TintOtherWriter;
    }
#endif
#if TINT_BUILD_GLSL_WRITER
    ++writersRun;
    if (!runWriter("GLSL", spirv,
        [](tint::core::ir::Module &module, std::string &error) -> size_t
        {
            tint::glsl::writer::Options options{};
            options.entry_point_name = entryPointName;
            options.bindings = glslBindings();
            auto result = tint::glsl::writer::Generate(module, options);
            if (result != tint::Success)
            {
                error = result.Failure().reason;
                return 0;
            }
            return result->glsl.size();
        }
    ))
    {
        return ExitCode::TintOtherWriter;
    }
#endif
#if TINT_BUILD_HLSL_WRITER
    ++writersRun;
    if (!runWriter("HLSL", spirv,
        [](tint::core::ir::Module &module, std::string &error) -> size_t
        {
            tint::hlsl::writer::Options options{};
            options.entry_point_name = entryPointName;
            options.bindings = tint::GenerateBindings(module, entryPointName, false, false);
            auto result = tint::hlsl::writer::Generate(module, options);
            if (result != tint::Success)
            {
                error = result.Failure().reason;
                return 0;
            }
            return result->hlsl.size();
        }
    ))
    {
        return ExitCode::TintOtherWriter;
    }
#endif
#if TINT_BUILD_MSL_WRITER
    ++writersRun;
    if (!runWriter("MSL", spirv,
        [](tint::core::ir::Module &module, std::string &error) -> size_t
        {
            tint::msl::writer::Options options{};
            options.entry_point_name = entryPointName;
            // MSL has no binding groups, so they are flattened, as tint's command-line tool does
            options.bindings = tint::GenerateBindings(module, entryPointName, true, true);
            // MSL has no array length of its own, so for the robustness checks on the runtime-sized array
            // it reads the buffer size from the immediate data at this offset (which Dawn would provide),
            // the same offset as tint's command-line tool uses (until 2026.8.26 it was a uniform buffer)
            options.array_length_from_constants.buffer_sizes_offset = 0x800;
            options.array_length_from_constants.bindpoint_to_size_index.emplace(
                tint::BindingPoint{ .group = 0, .binding = 0 },
                0
            );
            auto result = tint::msl::writer::Generate(module, options);
            if (result != tint::Success)
            {
                error = result.Failure().reason;
                return 0;
            }
            return result->msl.size();
        }
    ))
    {
        return ExitCode::TintOtherWriter;
    }
#endif
    if (writersRun == 0)
    {
        std::printf("    (none, the package was built without other writers)\n");
    }

    // 4. Dawn
#ifdef TEST_DAWN
    const int dawnResult = testDawn(spirv, wgsl->wgsl);
    if (dawnResult != ExitCode::Success)
    {
        return dawnResult;
    }
#else
    std::printf("Dawn: not tested, as the package was built without it\n");
#endif

    std::printf("All good\n");
    return ExitCode::Success;
}
