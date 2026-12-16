import ArcturusKit

func hex(_ value: UInt32) -> String {
    let digits = String(value, radix: 16)
    return "0x" + String(repeating: "0", count: 8 - digits.count) + digits
}

func pad(_ text: String, _ width: Int) -> String { text + String(repeating: " ", count: max(1, width - text.count)) }

func show(_ chips: [Chip]) {
    for chip in chips {
        print(pad(hex(chip.id), 12) + pad(chip.name, 22) + pad("a\(chip.generation)xx", 6) + chip.status)
    }
}

let arguments = Array(CommandLine.arguments.dropFirst())
switch arguments.first {
case "chips", nil:
    let all = Chip.all
    show(all)
    print("\n\(all.count) chips, \(all.filter(\.isSupported).count) taken as things are now")
case "find" where arguments.count > 1:
    let found = Chip.matching(arguments.dropFirst().joined(separator: " "))
    if found.isEmpty {
        print("no row matches. `arcturus chips` lists them all; tools/mk-chips.py adds a row from Mesa's table.")
    } else {
        show(found)
    }
default:
    print("""
    arcturus chips          every Adreno of the engine's table and what it waits for
    arcturus find TEXT      rows that match a chip id (0x43050a01) or a name (740, Adreno 640)

    A phone says what it has with:  adb shell cat /sys/class/kgsl/kgsl-3d0/gpu_model
    """)
}
