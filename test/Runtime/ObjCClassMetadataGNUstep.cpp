// RUN: %empty-directory(%t)
// RUN: %target-build-swift %S/Inputs/GNUstepMetadataNative.swift -Xfrontend -disable-objc-interop -emit-library -o %t/libGNUstepMetadataNative.so
// RUN: %target-build-swift %S/Inputs/GNUstepMetadataTagged.swift -Xfrontend -enable-objc-interop -Xfrontend -objc-runtime-vendor=gnustep -Xfrontend -disable-objc-attr-requires-foundation-module -I %S/Inputs/GNUstepMetadataClasses -L%gnustep-prefix/lib -emit-library -o %t/libGNUstepMetadataTagged.so
// RUN: %target-clang -x c++ %s -std=c++17 -fobjc-runtime=gnustep-2.0 -DSWIFT_GNUSTEP_OBJC_INTEROP=1 -DSWIFT_OBJC_INTEROP=0 -I%swift_src_root/include -I%swift_obj_root/include -I%swift_src_root/stdlib/include -I%swift_src_root/stdlib/public/SwiftShims -I%gnustep-prefix/include -L%gnustep-prefix/lib -L%swift-lib-dir/swift/%target-sdk-name -L%swift-lib-dir/swift/%target-sdk-name/%target-arch -L%t -Wl,--export-dynamic -Wl,-rpath,%t -Wl,-rpath,%gnustep-prefix/lib -lGNUstepMetadataNative -lGNUstepMetadataTagged -lswiftCore -lobjc -lstdc++ -ldl -pthread -o %t/test
// RUN: %target-run %t/test
// REQUIRES: executable_test, gnustep_runtime
// UNSUPPORTED: use_os_stdlib, back_deployment_runtime

#include "swift/Runtime/Casting.h"
#include "swift/Runtime/HeapObject.h"
#include "swift/Runtime/Metadata.h"
#include <atomic>
#include <cassert>
#include <cstdio>
#include <dlfcn.h>
#include <objc/runtime.h>
#include <thread>
#include <vector>

using namespace swift;
extern "C" id objc_opt_self(id);
extern "C" void *createNativeMetadataObject();
extern "C" const Metadata *nativeMetadataType();
extern "C" int32_t nativeMetadataLiveCount();
extern "C" void verifyGNUstepTaggedLayouts();
extern "C" void verifyGNUstepObjectErasure(const void *);

Class metadataRootReference __asm__("._OBJC_REF_CLASS_SwiftMetadataRoot");

static std::atomic<unsigned> references{1};
static unsigned initialized;
static unsigned selfMessages;
static Class instanceClass(id object, SEL) { return object_getClass(object); }
static Class classClass(id object, SEL) {
  return reinterpret_cast<Class>(object);
}
static id retainObject(id object, SEL) {
  ++references;
  return object;
}
static void releaseObject(id, SEL) {
  assert(references > 0);
  --references;
}
static void initializeClass(id, SEL) { ++initialized; }
static id sendSelf(id object, SEL) {
  ++selfMessages;
  return object;
}

static const ClassMetadata *asMetadataClass(Class cls) {
  return reinterpret_cast<const ClassMetadata *>(cls);
}

int main() {
  // Check real dynamic exports, not a test-provided definition or static copy.
  void *core = dlopen("libswiftCore.so", RTLD_NOW | RTLD_LOCAL);
  assert(core);
  for (const char *name :
       {"swift_getObjCClassMetadata", "swift_getObjCClassFromMetadata",
        "swift_getObjCClassFromMetadataConditional",
        "swift_getObjCClassFromObject", "objc_opt_self"})
    assert(dlsym(core, name));

  assert(!swift_getObjCClassMetadata(nullptr));
  assert(!swift_getObjCClassFromMetadata(nullptr));
  assert(!swift_getObjCClassFromMetadataConditional(nullptr));
  assert(!objc_opt_self(nil));

  Class root = objc_allocateClassPair(Nil, "SwiftMetadataRoot", 0);
  Class meta = object_getClass(reinterpret_cast<id>(root));
  assert(root && meta);
  assert(class_addMethod(root, sel_registerName("class"),
                         reinterpret_cast<IMP>(instanceClass), "#@:"));
  assert(class_addMethod(root, sel_registerName("retain"),
                         reinterpret_cast<IMP>(retainObject), "@@:"));
  assert(class_addMethod(root, sel_registerName("release"),
                         reinterpret_cast<IMP>(releaseObject), "v@:"));
  assert(class_addMethod(meta, sel_registerName("class"),
                         reinterpret_cast<IMP>(classClass), "#@:"));
  assert(class_addMethod(meta, sel_registerName("self"),
                         reinterpret_cast<IMP>(sendSelf), "@@:"));
  assert(class_addMethod(meta, sel_registerName("initialize"),
                         reinterpret_cast<IMP>(initializeClass), "v@:"));
  objc_registerClassPair(root);
  metadataRootReference = root;
  Class child = objc_allocateClassPair(root, "SwiftMetadataChild", 0);
  objc_registerClassPair(child);

  assert(initialized == 0);
  assert(objc_opt_self(reinterpret_cast<id>(root)) ==
         reinterpret_cast<id>(root));
  assert(initialized == 1 && selfMessages == 1);
  objc_opt_self(reinterpret_cast<id>(root));
  assert(initialized == 1 && selfMessages == 2);

  // Race the first lookup, including allocation of the unique wrapper.
  std::atomic<const Metadata *> first{nullptr};
  std::atomic<unsigned> ready{0};
  std::atomic<bool> start{false};
  std::vector<std::thread> threads;
  for (unsigned i = 0; i < 8; ++i) {
    threads.emplace_back([&] {
      ++ready;
      while (!start.load())
        std::this_thread::yield();
      for (unsigned j = 0; j < 1000; ++j) {
        auto metadata = swift_getObjCClassMetadata(asMetadataClass(root));
        const Metadata *empty = nullptr;
        first.compare_exchange_strong(empty, metadata);
        assert(first == metadata);
      }
    });
  }
  while (ready != 8)
    std::this_thread::yield();
  start = true;
  for (auto &thread : threads)
    thread.join();
  const Metadata *metadata = first;
  assert(metadata != reinterpret_cast<const Metadata *>(root));
  assert(metadata->getKind() == MetadataKind::ObjCClassWrapper);
  assert(swift_getObjCClassFromMetadata(metadata) == asMetadataClass(root));
  assert(swift_getObjCClassFromMetadataConditional(metadata) ==
         asMetadataClass(root));
  assert(!swift_getObjCClassFromMetadataConditional(
      &METADATA_SYM(EMPTY_TUPLE_MANGLING)));

  // A native Linux class metadata pointer is not an Objective-C class.
  const Metadata *native = nativeMetadataType();
  assert(!swift_getObjCClassFromMetadataConditional(native));

  id object = class_createInstance(child, 0);
  assert(object);
  auto childMetadata = swift_getObjCClassMetadata(asMetadataClass(child));
  assert(childMetadata != metadata);
  assert(swift_getObjectType(reinterpret_cast<HeapObject *>(object)) ==
         childMetadata);
  assert(swift_getObjCClassFromObject(reinterpret_cast<HeapObject *>(object)) ==
         asMetadataClass(child));
  auto metaMetadata = swift_getObjCClassMetadata(asMetadataClass(meta));
  assert(swift_getObjectType(reinterpret_cast<HeapObject *>(root)) ==
         metaMetadata);
  assert(swift_dynamicCastObjCClass(object, asMetadataClass(root)) == object);
  assert(swift_dynamicCastMetatype(childMetadata, metadata) == childMetadata);
  assert(!swift_dynamicCastMetatype(metadata, childMetadata));
  assert(!swift_dynamicCastMetatype(metadata, native));
  assert(!swift_dynamicCastMetatype(native, metadata));
  assert(swift_dynamicCastMetatypeUnconditional(
             childMetadata, metadata, nullptr, 0, 0) == childMetadata);
  assert(swift_dynamicCastMetatypeUnconditional(
             native, native, nullptr, 0, 0) == native);

  // Wrapper support must preserve the existing unconditional existential
  // metatype path, including native Swift classes and non-class values.
  auto anyObject = swift_getExistentialTypeMetadata(
      ProtocolClassConstraint::Class, nullptr, 0, nullptr);
  auto any = swift_getExistentialTypeMetadata(
      ProtocolClassConstraint::Any, nullptr, 0, nullptr);
  for (const Metadata *type : {metadata, childMetadata, native}) {
    assert(swift_dynamicCastMetatypeUnconditional(
               type, anyObject, nullptr, 0, 0) == type);
    assert(swift_dynamicCastMetatypeUnconditional(
               type, any, nullptr, 0, 0) == type);
  }
  auto emptyTuple = &METADATA_SYM(EMPTY_TUPLE_MANGLING);
  assert(swift_dynamicCastMetatypeUnconditional(
             emptyTuple, any, nullptr, 0, 0) == emptyTuple);

  // Value witnesses must retain/release with libobjc2, not Swift refcounts.
  auto witnesses = metadata->getValueWitnesses();
  assert(witnesses->size == sizeof(void *));
  assert(witnesses->extraInhabitantCount == 1);
  assert(!witnesses->flags.isPOD());
  id copy = nil;
  metadata->vw_initializeWithCopy(reinterpret_cast<OpaqueValue *>(&copy),
                                  reinterpret_cast<OpaqueValue *>(&object));
  assert(copy == object && references == 2);
  metadata->vw_destroy(reinterpret_cast<OpaqueValue *>(&copy));
  assert(references == 1);
  swift_unknownObjectRetain(object);
  assert(references == 2);
  swift_unknownObjectRelease(object);
  assert(references == 1);
  swift_nonatomic_unknownObjectRetain_n(object, 3);
  assert(references == 4);
  swift_nonatomic_unknownObjectRelease_n(object, 3);
  assert(references == 1);

  verifyGNUstepObjectErasure(object);
  assert(references == 1);
  // Also exercise an opened existential whose static and dynamic classes
  // match. It must not fall back to native Swift refcounts during bridging.
  id exactObject = class_createInstance(root, 0);
  assert(exactObject);
  verifyGNUstepObjectErasure(exactObject);
  assert(references == 1);
  object_dispose(exactObject);

  // Tagged GNUstep objects are valid even below the native heap's first valid
  // address; the wrapper's extra-inhabitant witnesses must not classify them
  // as Optional.none, and retain/release must not dereference them.
  assert(objc_registerSmallObjectClass_np(root, 1));
  id tagged = reinterpret_cast<id>(uintptr_t(1));
  assert(swift_getObjectType(reinterpret_cast<HeapObject *>(tagged)) ==
         metadata);
  assert(metadata->vw_getEnumTagSinglePayload(
             reinterpret_cast<OpaqueValue *>(&tagged), 1) == 0);
  id empty = nil;
  assert(metadata->vw_getEnumTagSinglePayload(
             reinterpret_cast<OpaqueValue *>(&empty), 1) == 1);
  metadata->vw_initializeWithCopy(reinterpret_cast<OpaqueValue *>(&copy),
                                  reinterpret_cast<OpaqueValue *>(&tagged));
  metadata->vw_destroy(reinterpret_cast<OpaqueValue *>(&copy));
  swift_unknownObjectRetain(tagged);
  swift_unknownObjectRelease(tagged);
  assert(references == 1);

  verifyGNUstepTaggedLayouts();

  object_dispose(object);

  assert(nativeMetadataLiveCount() == 0);
  auto nativeObject = static_cast<HeapObject *>(createNativeMetadataObject());
  assert(nativeMetadataLiveCount() == 1);
  assert(swift_getObjectType(nativeObject) == native);
  assert(!swift_dynamicCastObjCClass(nativeObject, asMetadataClass(root)));
  assert(!swift_getObjCClassFromObject(nativeObject));
  swift_unknownObjectRetain_n(nativeObject, 2);
  swift_nonatomic_unknownObjectRetain(nativeObject);
  swift_nonatomic_unknownObjectRelease_n(nativeObject, 2);
  swift_unknownObjectRelease_n(nativeObject, 2);
  assert(nativeMetadataLiveCount() == 0);
  dlclose(core);
  puts("GNUstep metadata runtime tests passed");
}
