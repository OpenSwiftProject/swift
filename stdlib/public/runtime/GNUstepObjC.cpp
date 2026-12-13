//===--- GNUstepObjC.cpp - Imported GNUstep class support -------------------===//
//
// This source file is part of the Swift.org open source project
//
// Copyright (c) 2026 the Swift project authors
// Licensed under Apache License v2.0 with Runtime Library Exception
//
// See https://swift.org/LICENSE.txt for license information
//
//===----------------------------------------------------------------------===//

#include "GNUstepObjC.h"

#if SWIFT_OBJC_RUNTIME_GNUSTEP
#include "Private.h"
#include "swift/Runtime/Casting.h"
#include "swift/Runtime/HeapObject.h"
#include "swift/Runtime/Metadata.h"

using namespace swift;

static_assert(GNUstepSmallObjectMask == OBJC_SMALL_OBJECT_MASK,
              "tagged-pointer mask does not match libobjc2");

// libobjc2 does not provide Apple's optimized self entry point. A real message
// send is required: +initialize and overridden -/+self must still run.
SWIFT_RUNTIME_EXPORT
id objc_opt_self(id object) {
  SEL sel = sel_registerName("self");
  return reinterpret_cast<id (*)(id, SEL)>(objc_msg_lookup(object, sel))(object,
                                                                      sel);
}

const ClassMetadata *swift::swift_getObjCClassFromObject(HeapObject *object) {
  auto cls = _swift_getClass(object);
  if (gnustep::isNativeClass(cls))
    return nullptr; // A native Linux Swift class is not an ObjC class object.

  id value = reinterpret_cast<id>(object);
  SEL sel = sel_registerName("class");
  Class formalClass = reinterpret_cast<Class (*)(id, SEL)>(
      objc_msg_lookup(value, sel))(value, sel);
  if (class_isMetaClass(object_getClass(value)))
    formalClass = object_getClass(reinterpret_cast<id>(formalClass));
  return reinterpret_cast<const ClassMetadata *>(formalClass);
}

const Metadata *swift::gnustep::getObjectType(HeapObject *object) {
  auto cls = _swift_getClass(object);
  if (isNativeClass(cls))
    return cls;
  return swift_getObjCClassMetadata(swift_getObjCClassFromObject(object));
}

void *swift::swift_unknownObjectRetain(void *object) {
  if (isObjCTaggedPointerOrNull(object))
    return object;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_retain(static_cast<HeapObject *>(object));
  return objc_retain(static_cast<id>(object));
}

void swift::swift_unknownObjectRelease(void *object) {
  if (isObjCTaggedPointerOrNull(object))
    return;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_release(static_cast<HeapObject *>(object));
  objc_release(static_cast<id>(object));
}

void *swift::swift_nonatomic_unknownObjectRetain(void *object) {
  if (isObjCTaggedPointerOrNull(object))
    return object;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_nonatomic_retain(static_cast<HeapObject *>(object));
  return objc_retain(static_cast<id>(object));
}

void swift::swift_nonatomic_unknownObjectRelease(void *object) {
  if (isObjCTaggedPointerOrNull(object))
    return;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_nonatomic_release(static_cast<HeapObject *>(object));
  objc_release(static_cast<id>(object));
}

void *swift::swift_unknownObjectRetain_n(void *object, int n) {
  if (isObjCTaggedPointerOrNull(object))
    return object;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_retain_n(static_cast<HeapObject *>(object), n);
  for (int i = 0; i < n; ++i)
    objc_retain(static_cast<id>(object));
  return object;
}

void swift::swift_unknownObjectRelease_n(void *object, int n) {
  if (isObjCTaggedPointerOrNull(object))
    return;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_release_n(static_cast<HeapObject *>(object), n);
  for (int i = 0; i < n; ++i)
    objc_release(static_cast<id>(object));
}

void *swift::swift_nonatomic_unknownObjectRetain_n(void *object, int n) {
  if (isObjCTaggedPointerOrNull(object))
    return object;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_nonatomic_retain_n(static_cast<HeapObject *>(object), n);
  for (int i = 0; i < n; ++i)
    objc_retain(static_cast<id>(object));
  return object;
}

void swift::swift_nonatomic_unknownObjectRelease_n(void *object, int n) {
  if (isObjCTaggedPointerOrNull(object))
    return;
  if (gnustep::isNativeClass(_swift_getClassOfAllocated(object)))
    return swift_nonatomic_release_n(static_cast<HeapObject *>(object), n);
  for (int i = 0; i < n; ++i)
    objc_release(static_cast<id>(object));
}

const ClassMetadata *
swift::swift_dynamicCastObjCClassMetatype(const ClassMetadata *source,
                                          const ClassMetadata *target) {
  if (!source || !target || gnustep::isNativeClass(source) ||
      gnustep::isNativeClass(target))
    return nullptr;
  for (Class cls = gnustep::asClass(source); cls;
       cls = class_getSuperclass(cls))
    if (cls == gnustep::asClass(target))
      return source;
  return nullptr;
}

const void *swift::swift_dynamicCastObjCClass(const void *object,
                                              const ClassMetadata *target) {
  if (!object)
    return nullptr;
  if (swift_dynamicCastObjCClassMetatype(_swift_getClass(object), target))
    return object;
  return nullptr;
}

const void *swift::swift_dynamicCastObjCClassUnconditional(
    const void *object, const ClassMetadata *target, const char *, unsigned,
    unsigned) {
  if (!object || swift_dynamicCastObjCClass(object, target))
    return object;
  swift_dynamicCastFailure(gnustep::getObjectType(static_cast<HeapObject *>(
                               const_cast<void *>(object))),
                           swift_getObjCClassMetadata(target));
}

const ClassMetadata *swift::swift_dynamicCastObjCClassMetatypeUnconditional(
    const ClassMetadata *source, const ClassMetadata *target, const char *,
    unsigned, unsigned) {
  if (auto result = swift_dynamicCastObjCClassMetatype(source, target))
    return result;
  swift_dynamicCastFailure(swift_getObjCClassMetadata(source),
                           swift_getObjCClassMetadata(target));
}
#endif
