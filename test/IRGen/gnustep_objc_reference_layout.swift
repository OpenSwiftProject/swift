// RUN: %target-swift-frontend -target aarch64-unknown-linux-gnu -parse-stdlib -module-name Swift -enable-objc-interop -objc-runtime-vendor=gnustep -disable-objc-attr-requires-foundation-module -I %S/Inputs/GNUstepClassSymbols -emit-ir %s -o - | %FileCheck %s --check-prefix=GNUSTEP
// RUN: %target-swift-frontend -target x86_64-unknown-linux-gnu -parse-stdlib -module-name Swift -enable-objc-interop -objc-runtime-vendor=gnustep -disable-objc-attr-requires-foundation-module -I %S/Inputs/GNUstepClassSymbols -emit-ir %s -o - | %FileCheck %s --check-prefix=GNUSTEP
// RUN: %target-swift-frontend -target x86_64-apple-macosx10.15 -parse-stdlib -module-name Swift -enable-objc-interop -disable-objc-attr-requires-foundation-module -I %S/Inputs/GNUstepClassSymbols -emit-ir %s -o - | %FileCheck %s --check-prefix=APPLE

import GNUstepClassSymbols

// A GNUstep imported reference has only one extra inhabitant (nil). The first
// empty case uses nil; a second empty case must add a tag byte. In particular,
// low-address tagged objects must never be interpreted as empty enum cases.
// Apple retains its existing low-address extra inhabitants and eight-byte enum.
enum ImportedChoice {
  case object(First)
  case firstEmpty
  case secondEmpty
}

// GNUSTEP: @"$ss14ImportedChoiceOWV" = {{.*}}i64 9, i64 16,
// APPLE: @"$ss14ImportedChoiceOWV" = {{.*}}i64 8, i64 8,

func roundTrip(_ value: ImportedChoice) -> ImportedChoice { value }

// The nil-only rule must not change Swift-owned class reference layouts.
class Native {}
enum NativeChoice {
  case object(Native)
  case firstEmpty
  case secondEmpty
}

// GNUSTEP: @"$ss12NativeChoiceOWV" = {{.*}}i64 8, i64 8,
// APPLE: @"$ss12NativeChoiceOWV" = {{.*}}i64 8, i64 8,

func roundTripNative(_ value: NativeChoice) -> NativeChoice { value }
