// Deliberately compiled without Objective-C interop. GNUstep imports must
// coexist with native Swift classes from the stdlib and ordinary Linux modules.
private var liveCount: Int32 = 0
private final class NativeMetadataObject {
  init() { liveCount += 1 }
  deinit { liveCount -= 1 }
}

@_cdecl("createNativeMetadataObject")
public func createNativeMetadataObject() -> UnsafeMutableRawPointer {
  Unmanaged.passRetained(NativeMetadataObject()).toOpaque()
}

@_cdecl("nativeMetadataType")
public func nativeMetadataType() -> UnsafeRawPointer {
  unsafeBitCast(NativeMetadataObject.self, to: UnsafeRawPointer.self)
}

@_cdecl("nativeMetadataLiveCount")
public func nativeMetadataLiveCount() -> Int32 { liveCount }
