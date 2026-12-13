# Imported GNUstep Objective-C class metadata

This opt-in runtime capability addresses
[OpenSwiftProject/swift#2](https://github.com/OpenSwiftProject/swift/issues/2).
It is not a Darwin-compatible Objective-C runtime or support for Swift-defined
class emission in GNUstep-interoperating compilation units.

## Build configuration

For the legacy toolchain build, set:

```text
SWIFT_STDLIB_ENABLE_OBJC_INTEROP=OFF
SWIFT_STDLIB_OBJC_RUNTIME_VENDOR=gnustep
CMAKE_PREFIX_PATH=/path/to/gnustep
```

The standalone `Runtimes/Core` equivalent is
`SwiftCore_ENABLE_OBJC_INTEROP=OFF` and
`SwiftCore_OBJC_RUNTIME_VENDOR=gnustep`. The vendor defaults to empty (no
Objective-C runtime) on ordinary Linux builds. GNUstep support requires Linux
and libobjc2 headers and libraries, including `objc/objc-arc.h`; `libswiftCore`
acquires a dependency on libobjc2, but not on GNUstep Foundation. Instead of
`CMAKE_PREFIX_PATH`, the locations can be given directly with
`SWIFT_GNUSTEP_OBJC_INCLUDE_DIR` and `SWIFT_GNUSTEP_OBJC_LIBRARY`
(`SwiftCore_GNUSTEP_OBJC_*` for the standalone build).

The vendor option mirrors the compiler's `-objc-runtime-vendor`. In the runtime
sources it defines `SWIFT_OBJC_RUNTIME_GNUSTEP`, from which
`swift/Runtime/Config.h` derives:

| Macro | Apple | GNUstep | None |
| --- | --- | --- | --- |
| `SWIFT_OBJC_INTEROP` (Swift classes are Objective-C classes) | 1 | 0 | 0 |
| `SWIFT_OBJC_RUNTIME_GNUSTEP` (libobjc2-specific paths) | 0 | 1 | 0 |
| `SWIFT_HAS_OBJC_RUNTIME` (Objective-C objects and classes can be imported) | 1 | 1 | 0 |

Only the runtime target sees the libobjc2 headers. Other standard library
targets receive the definition but no additional include directory.

Compile clients with `-enable-objc-interop -objc-runtime-vendor=gnustep`.
The compiler and runtime changes must ship together. Rebuild GNUstep clients:
the imported-reference enum layout is not compatible with the earlier alpha
frontend, which incorrectly used native heap-pointer extra inhabitants.

Do not set `SWIFT_OBJC_INTEROP=1` globally. That selects Darwin's Swift class
layout and Foundation-dependent runtime paths, whereas the Linux standard
library, SwiftPM, and its dependencies use the native Linux Swift class ABI.

## Representation and ownership

- Registered GNUstep class objects remain opaque libobjc2 pointers. They are
  never treated as Swift metadata and their fields are never read using
  Darwin's `class_data_bits_t` layout.
- `swift_getObjCClassMetadata` returns a thread-safe, uniqued
  `ObjCClassWrapperMetadata`. The reverse conversions accept only such
  wrappers; the conditional API rejects native Swift and value metadata.
- Imported-class value witnesses use `objc_retain`/`objc_release`. Mixed strong
  reference operations distinguish native Linux Swift objects (compiled with
  Objective-C interop disabled) from GNUstep
  objects, including libobjc2 tagged pointers.
- Imported-class references have exactly one extra inhabitant, nil. Their
  compiler enum layout and runtime value witnesses agree, including nested
  Optionals. Low-address GNUstep tagged objects are valid values, not empty
  enum cases. Native Swift class reference layout is unchanged.
- `objc_opt_self` performs an actual message send, preserving `+initialize`
  and overridden `self` behavior; it is not an identity shim.
- Metadata lookup, object/metatype casts, superclass queries, and type names
  use libobjc2. Reflection exposes an opaque class mirror, not fabricated
  Swift field descriptors for Objective-C ivars.
- `Any` extraction also handles an opened existential whose static and dynamic
  imported class are identical, avoiding the native stdlib's Swift-refcounted
  `unsafeBitCast` fallback.

## Regression coverage

`test/Runtime/ObjCClassMetadataGNUstep.cpp` tests dynamic runtime exports,
concurrent first lookup, wrapper identity and round trips, negative inputs,
class/metatype casts, initialization, tagged-pointer value witnesses, ownership,
and coexistence with a native Swift class. A second Swift helper exercises real
low-address tagged objects in nested Optional arrays and `Any`. Enable it in a
GNUstep-enabled runtime build with `lit --param gnustep_prefix=/path/to/gnustep`;
it is separate from the Darwin-only `objc_interop` lit feature.

`test/IRGen/gnustep_objc_reference_layout.swift` checks imported and native
reference enum layouts for GNUstep AArch64/x86_64 and the unchanged Apple path.
The toolchain example and Docker fixture additionally exercise direct Swift
allocation, `Any` casts, generic containers, nested Optionals, type-name lookup,
and final release in both Debug and Release, without `ObjCInteropShim.c`.

## Local validation (2026-10-07)

The Linux AArch64 frontend and full `libswiftCore` built through the legacy
toolchain CMake path; the standalone Core build also passed. Six focused lit
tests passed in the default mode, and the runtime test passed at `-O` as well.
The GNUstep-disabled runtime C++ objects still compile.

A local image combining the new frontend, compiler support libraries, and
runtime with the existing SwiftPM/Foundation companions passed clean Debug and
Release `swift build`, `swift run`, and `swift test` for both the built-in
fixture and real example. XCTest, Swift Testing, selector-only DSOs, and the
manual shared-library runner passed. Full-source Docker CI and publication
remain separate delivery gates; no released image is implied by these results.

### Vendor option revalidation (2026-12-06)

After the build switch became `SWIFT_STDLIB_OBJC_RUNTIME_VENDOR` /
`SwiftCore_OBJC_RUNTIME_VENDOR`, the legacy `libswiftCore`, the standalone Core
runtime, and the vendor-less standalone runtime objects were rebuilt on Linux
AArch64. Both GNUstep libraries export the same dynamic symbols as their
2026-10-07 counterparts. The six lit tests above and
`test/Frontend/objc_runtime_vendor.swift` passed, as did the runtime test at
`-O`, and the release smoke passed again for both packages. This is the same
kind of local, incrementally assembled image; it is not a full-source CI run.

## Runtime compatibility audit

The pinned libobjc2 v2.3 does not export `_objc_empty_cache`,
`objc_readClassPair`, `objc_constructInstance`, `objc_destructInstance`, or
`_objc_realizeClassFromSwift`. The GNUstep-enabled native-ABI `libswiftCore`
neither defines nor references these Darwin class-emission helpers. The
old `GNUstepObjCCompatibility.mm` stubs are behind `SWIFT_OBJC_INTEROP` and
are not enabled by this mode. Implementing real class registration and
construction/destruction semantics remains a prerequisite for Swift-defined
class support; do not enable the old no-op stubs to satisfy linkage.

## Not covered by this capability

Swift-defined classes in GNUstep-interoperating compilation units (including
`@objc` classes and subclasses), GNUstep protocol metadata/conformances,
weak/unowned references, Foundation value bridging, and the Swift `ObjectiveC`
overlay remain separate work. General tagged-object transport through native
Linux `AnyObject`/bridge-object generic layouts is also not established; this
change only supplies the tagged-pointer layout guarantee for imported class
metadata. A passing imported-class demo must not be described as complete,
Darwin-equivalent Objective-C interoperability. Runtime execution validation is
Linux AArch64; x86_64/Apple IR checks do not establish runtime support there.
