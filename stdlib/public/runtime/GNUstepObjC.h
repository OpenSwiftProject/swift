//===--- GNUstepObjC.h - Imported GNUstep class support ----------*- C++ -*-===//
//
// This source file is part of the Swift.org open source project
//
// Copyright (c) 2026 the Swift project authors
// Licensed under Apache License v2.0 with Runtime Library Exception
//
// See https://swift.org/LICENSE.txt for license information
//
//===----------------------------------------------------------------------===//

#ifndef SWIFT_RUNTIME_GNUSTEP_OBJC_H
#define SWIFT_RUNTIME_GNUSTEP_OBJC_H

#include "swift/Runtime/Config.h"

#if SWIFT_GNUSTEP_OBJC_INTEROP
#include "swift/ABI/Metadata.h"
#include <objc/runtime.h>

#include <objc/message.h>
#include <objc/objc-arc.h>

namespace swift {
namespace gnustep {

/// Native Linux Swift metadata has a literal Class kind (zero) in its first
/// word. A registered GNUstep class has a non-null metaclass pointer there.
/// Do not inspect Darwin's class_data_bits_t: that slot is GNUstep's version.
inline bool isNativeClass(const ClassMetadata *cls) {
  return cls && *reinterpret_cast<const uintptr_t *>(cls) ==
                    static_cast<uintptr_t>(MetadataKind::Class);
}

inline Class asClass(const void *cls) {
  return reinterpret_cast<Class>(const_cast<void *>(cls));
}

const Metadata *getObjectType(HeapObject *object);

} // namespace gnustep
} // namespace swift
#endif
#endif
