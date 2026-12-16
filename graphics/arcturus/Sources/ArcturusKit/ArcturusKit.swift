import CArcturus

/// One Adreno of the engine's table (chip.hpp, made from Mesa's device table).
public struct Chip: Equatable, Sendable {
    /// The device tree's qcom,chipid without the speed bin; a low byte of 0xff stands for any patch level.
    public let id: UInt32
    /// Mesa's name for the part.
    public let name: String
    public let generation: UInt32
    /// A phone has run it.
    public let verified: Bool

    /// What stands between this chip and being taken, in words.
    public var status: String { Chip.status(of: id) }
    /// Whether the engine opens a device for it as things are now.
    public var isSupported: Bool { arcturus_engine_chip_known(id) }

    public static func status(of id: UInt32) -> String { String(cString: arcturus_engine_chip_status(id)) }

    /// Every row of the table.
    public static var all: [Chip] {
        (0..<arcturus_engine_chip_count()).compactMap { index in
            var id: UInt32 = 0
            var name: UnsafePointer<CChar>?
            var generation: UInt32 = 0
            var verified = false
            guard arcturus_engine_chip_at(index, &id, &name, &generation, &verified), let name else { return nil }
            return Chip(id: id, name: String(cString: name), generation: generation, verified: verified)
        }
    }

    /// The rows a person means by `query`: a chip id ("0x43050a01"), or a part of a name ("740", "Adreno 7c").
    /// Android names its GPU "Adreno740v2": the word and the revision are dropped, the number is matched.
    public static func matching(_ query: String) -> [Chip] {
        var wanted = query.lowercased().filter { !$0.isWhitespace }
        if wanted.hasPrefix("0x"), let id = UInt32(wanted.dropFirst(2), radix: 16) {
            return all.filter { $0.id == id || ($0.id & 0xff == 0xff && $0.id >> 8 == id >> 8) }
        }
        if wanted.hasPrefix("adreno") {
            wanted.removeFirst("adreno".count)
            let number = wanted.prefix { $0.isNumber }
            if !number.isEmpty, wanted.dropFirst(number.count).hasPrefix("v") { wanted = String(number) }
        }
        guard !wanted.isEmpty else { return [] }
        return all.filter { $0.name.lowercased().filter { !$0.isWhitespace }.contains(wanted) }
    }
}

/// An error of the engine, in its own words.
public struct EngineError: Error, CustomStringConvertible {
    public let description: String
    static var last: EngineError { EngineError(description: String(cString: arcturus_engine_error())) }
}

/// A GPU device. `Device.fake()` runs the command stream in this process, so code using the engine can be tried
/// on a computer.
public final class Device {
    let handle: OpaquePointer

    private init(_ handle: OpaquePointer) { self.handle = handle }
    deinit { arcturus_engine_close(handle) }

    /// The phone's GPU. Throws where there is none (a computer) or the engine does not take it.
    public static func system() throws -> Device {
        guard let handle = arcturus_engine_open() else { throw EngineError.last }
        return Device(handle)
    }

    public static func fake() throws -> Device {
        guard let handle = arcturus_engine_open_fake() else { throw EngineError.last }
        return Device(handle)
    }

    public func makeBuffer(length: Int) throws -> Buffer {
        guard length > 0, let buffer = arcturus_engine_buffer_new(handle, UInt64(length)) else { throw EngineError.last }
        return Buffer(device: self, handle: buffer, length: length)
    }
}

/// GPU memory with its CPU mapping.
public final class Buffer {
    public let length: Int
    private let device: Device  // the buffer keeps its device open
    private let handle: OpaquePointer

    init(device: Device, handle: OpaquePointer, length: Int) {
        self.device = device
        self.handle = handle
        self.length = length
    }
    deinit { arcturus_engine_buffer_free(handle) }

    public var contents: UnsafeMutableRawBufferPointer {
        UnsafeMutableRawBufferPointer(start: arcturus_engine_buffer_contents(handle), count: length)
    }
}
