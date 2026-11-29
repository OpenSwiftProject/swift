import GNUstepMetadataClasses

@inline(never)
private func identity<T>(_ value: T) -> T { value }

@inline(never)
private func layout<T>(_: T.Type) -> (Int, Int) {
  (MemoryLayout<T>.size, MemoryLayout<T>.stride)
}

@_cdecl("verifyGNUstepObjectErasure")
public func verifyGNUstepObjectErasure(_ pointer: UnsafeRawPointer) {
  let value = Unmanaged<SwiftMetadataRoot>.fromOpaque(pointer).takeUnretainedValue()
  let erased: Any = identity(value)
  let object = erased as AnyObject
  precondition(object === value)
  precondition(object is SwiftMetadataRoot)
}

// The C++ test registers the low-address tag 1 for SwiftMetadataRoot before
// calling us. It is a valid object, not the extra inhabitant at address 1 that
// the native Linux heap-pointer layout would otherwise reserve.
@_cdecl("verifyGNUstepTaggedLayouts")
public func verifyGNUstepTaggedLayouts() {
  let tagged = unsafeBitCast(UInt(1), to: SwiftMetadataRoot.self)
  let values: [SwiftMetadataRoot??] = [.some(.some(tagged)), .some(nil), nil]
  let copies = identity(values)
  precondition(copies[0]!! === tagged)
  precondition(copies[1] != nil && copies[1]! == nil)
  precondition(copies[2] == nil)
  let runtimeLayout = layout(SwiftMetadataRoot??.self)
  precondition(runtimeLayout.0 == MemoryLayout<SwiftMetadataRoot??>.size)
  precondition(runtimeLayout.1 == MemoryLayout<SwiftMetadataRoot??>.stride)
  let erased: Any = identity(tagged)
  precondition(erased is SwiftMetadataRoot)
  precondition((erased as! SwiftMetadataRoot) === tagged)
}
