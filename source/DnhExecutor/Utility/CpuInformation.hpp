#pragma once
#include <libcpuid.h>

class CpuInformation final {
  Box<cpu_id_t> data = std::make_unique<cpu_id_t>();

public:
  CpuInformation();

  std::string_view vendor() const { return data->vendor_str; }

  std::string_view brand() const { return data->brand_str; }

  bool isIntel() const { return data->vendor == VENDOR_INTEL; }

  bool isAmd() const { return data->vendor == VENDOR_AMD; }

  int family() const { return data->x86.ext_family; }

  int model() const { return data->x86.ext_model; }

  int stepping() const { return data->x86.stepping; }

#define D_FLAG(feature)                                                                                                \
  bool Flag##feature() const { return data->flags[CPU_FEATURE_##feature]; }
  D_FLAG(FPU)           /*!< Floating point unit */
  D_FLAG(VME)           /*!< Virtual mode extension */
  D_FLAG(DE)            /*!< Debugging extension */
  D_FLAG(PSE)           /*!< Page size extension */
  D_FLAG(TSC)           /*!< Time-stamp counter */
  D_FLAG(MSR)           /*!< Model-specific regsisters, RDMSR/WRMSR supported */
  D_FLAG(PAE)           /*!< Physical address extension */
  D_FLAG(MCE)           /*!< Machine check exception */
  D_FLAG(CX8)           /*!< CMPXCHG8B instruction supported */
  D_FLAG(APIC)          /*!< APIC support */
  D_FLAG(MTRR)          /*!< Memory type range registers */
  D_FLAG(SEP)           /*!< SYSENTER / SYSEXIT instructions supported */
  D_FLAG(PGE)           /*!< Page global enable */
  D_FLAG(MCA)           /*!< Machine check architecture */
  D_FLAG(CMOV)          /*!< CMOVxx instructions supported */
  D_FLAG(PAT)           /*!< Page attribute table */
  D_FLAG(PSE36)         /*!< 36-bit page address extension */
  D_FLAG(PN)            /*!< Processor serial # implemented (Intel P3 only) */
  D_FLAG(CLFLUSH)       /*!< CLFLUSH instruction supported */
  D_FLAG(DTS)           /*!< Debug store supported */
  D_FLAG(ACPI)          /*!< ACPI support (power states) */
  D_FLAG(MMX)           /*!< MMX instruction set supported */
  D_FLAG(FXSR)          /*!< FXSAVE / FXRSTOR supported */
  D_FLAG(SSE)           /*!< Streaming-SIMD Extensions (SSE) supported */
  D_FLAG(SSE2)          /*!< SSE2 instructions supported */
  D_FLAG(SS)            /*!< Self-snoop */
  D_FLAG(HT)            /*!< Hyper-threading supported (but might be disabled) */
  D_FLAG(TM)            /*!< Thermal monitor */
  D_FLAG(IA64)          /*!< IA64 supported (Itanium only) */
  D_FLAG(PBE)           /*!< Pending-break enable */
  D_FLAG(PNI)           /*!< PNI (SSE3) instructions supported */
  D_FLAG(PCLMUL)        /*!< PCLMULQDQ instruction supported */
  D_FLAG(DTS64)         /*!< 64-bit Debug store supported */
  D_FLAG(MONITOR)       /*!< MONITOR / MWAIT supported */
  D_FLAG(DS_CPL)        /*!< CPL Qualified Debug Store */
  D_FLAG(VMX)           /*!< Virtualization technology supported */
  D_FLAG(SMX)           /*!< Safer mode exceptions */
  D_FLAG(EST)           /*!< Enhanced SpeedStep */
  D_FLAG(TM2)           /*!< Thermal monitor 2 */
  D_FLAG(SSSE3)         /*!< SSSE3 instructionss supported (this is different from SSE3!) */
  D_FLAG(CID)           /*!< Context ID supported */
  D_FLAG(CX16)          /*!< CMPXCHG16B instruction supported */
  D_FLAG(XTPR)          /*!< Send Task Priority Messages disable */
  D_FLAG(PDCM)          /*!< Performance capabilities MSR supported */
  D_FLAG(DCA)           /*!< Direct cache access supported */
  D_FLAG(SSE4_1)        /*!< SSE 4.1 instructions supported */
  D_FLAG(SSE4_2)        /*!< SSE 4.2 instructions supported */
  D_FLAG(SYSCALL)       /*!< SYSCALL / SYSRET instructions supported */
  D_FLAG(XD)            /*!< Execute disable bit supported */
  D_FLAG(MOVBE)         /*!< MOVBE instruction supported */
  D_FLAG(POPCNT)        /*!< POPCNT instruction supported */
  D_FLAG(AES)           /*!< AES* instructions supported */
  D_FLAG(XSAVE)         /*!< XSAVE/XRSTOR/etc instructions supported */
  D_FLAG(OSXSAVE)       /*!< non-privileged copy of OSXSAVE supported */
  D_FLAG(AVX)           /*!< Advanced vector extensions supported */
  D_FLAG(MMXEXT)        /*!< AMD MMX-extended instructions supported */
  D_FLAG(3DNOW)         /*!< AMD 3DNow! instructions supported */
  D_FLAG(3DNOWEXT)      /*!< AMD 3DNow! extended instructions supported */
  D_FLAG(NX)            /*!< No-execute bit supported */
  D_FLAG(FXSR_OPT)      /*!< FFXSR: FXSAVE and FXRSTOR optimizations */
  D_FLAG(RDTSCP)        /*!< RDTSCP instruction supported (AMD-only) */
  D_FLAG(LM)            /*!< Long mode (x86_64/EM64T) supported */
  D_FLAG(LAHF_LM)       /*!< LAHF/SAHF supported in 64-bit mode */
  D_FLAG(CMP_LEGACY)    /*!< core multi-processing legacy mode */
  D_FLAG(SVM)           /*!< AMD Secure virtual machine */
  D_FLAG(ABM)           /*!< LZCNT instruction support */
  D_FLAG(MISALIGNSSE)   /*!< Misaligned SSE supported */
  D_FLAG(SSE4A)         /*!< SSE 4a from AMD */
  D_FLAG(3DNOWPREFETCH) /*!< PREFETCH/PREFETCHW support */
  D_FLAG(OSVW)          /*!< OS Visible Workaround (AMD) */
  D_FLAG(IBS)           /*!< Instruction-based sampling */
  D_FLAG(SSE5)          /*!< SSE 5 instructions supported (deprecated, will never be 1) */
  D_FLAG(SKINIT)        /*!< SKINIT / STGI supported */
  D_FLAG(WDT)           /*!< Watchdog timer support */
  D_FLAG(TS)            /*!< Temperature sensor */
  D_FLAG(FID)           /*!< Frequency ID control */
  D_FLAG(VID)           /*!< Voltage ID control */
  D_FLAG(TTP)           /*!< THERMTRIP */
  D_FLAG(TM_AMD)        /*!< AMD-specified hardware thermal control */
  D_FLAG(STC)           /*!< Software thermal control */
  D_FLAG(100MHZSTEPS)   /*!< 100 MHz multiplier control */
  D_FLAG(HWPSTATE)      /*!< Hardware P-state control */
  D_FLAG(CONSTANT_TSC)  /*!< TSC ticks at constant rate */
  D_FLAG(XOP)           /*!< The XOP instruction set (same as the old CPU_FEATURE_SSE5) */
  D_FLAG(FMA3)          /*!< The FMA3 instruction set */
  D_FLAG(FMA4)          /*!< The FMA4 instruction set */
  D_FLAG(TBM)           /*!< Trailing bit manipulation instruction support */
  D_FLAG(F16C)          /*!< 16-bit FP convert instruction support */
  D_FLAG(RDRAND)        /*!< RdRand instruction */
  D_FLAG(X2APIC)      /*!< x2APIC, APIC_BASE.EXTD, MSRs 0000_0800h...0000_0BFFh 64-bit ICR (+030h but not +031h), no DFR
                         (+00Eh), SELF_IPI (+040h) also see standard level 0000_000Bh */
  D_FLAG(CPB)         /*!< Core performance boost */
  D_FLAG(APERFMPERF)  /*!< MPERF/APERF MSRs support */
  D_FLAG(PFI)         /*!< Processor Feedback Interface support */
  D_FLAG(PA)          /*!< Processor accumulator */
  D_FLAG(AVX2)        /*!< AVX2 instructions */
  D_FLAG(BMI1)        /*!< BMI1 instructions */
  D_FLAG(BMI2)        /*!< BMI2 instructions */
  D_FLAG(HLE)         /*!< Hardware Lock Elision prefixes */
  D_FLAG(RTM)         /*!< Restricted Transactional Memory instructions */
  D_FLAG(AVX512F)     /*!< AVX-512 Foundation */
  D_FLAG(AVX512DQ)    /*!< AVX-512 Double/Quad granular insns */
  D_FLAG(AVX512PF)    /*!< AVX-512 Prefetch */
  D_FLAG(AVX512ER)    /*!< AVX-512 Exponential/Reciprocal */
  D_FLAG(AVX512CD)    /*!< AVX-512 Conflict detection */
  D_FLAG(SHA_NI)      /*!< SHA-1/SHA-256 instructions */
  D_FLAG(AVX512BW)    /*!< AVX-512 Byte/Word granular insns */
  D_FLAG(AVX512VL)    /*!< AVX-512 128/256 vector length extensions */
  D_FLAG(SGX)         /*!< SGX extensions. Non-autoritative, check cpu_id_t::sgx::present to verify presence */
  D_FLAG(RDSEED)      /*!< RDSEED instruction */
  D_FLAG(ADX)         /*!< ADX extensions (arbitrary precision) */
  D_FLAG(AVX512VNNI)  /*!< AVX-512 Vector Neural Network Instructions */
  D_FLAG(AVX512VBMI)  /*!< AVX-512 Vector Bit ManipulationInstructions (version 1) */
  D_FLAG(AVX512VBMI2) /*!< AVX-512 Vector Bit ManipulationInstructions (version 2) */
  D_FLAG(HYPERVISOR)  /*!< Hypervisor present (always zero on physical CPUs) */
#undef D_FLAG
};
