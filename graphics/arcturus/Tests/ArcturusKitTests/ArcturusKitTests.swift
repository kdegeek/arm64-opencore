import XCTest

@testable import ArcturusKit

final class ArcturusKitTests: XCTestCase {
    func testTheTableReadsAndOnePhoneHasRun() {
        let all = Chip.all
        XCTAssertGreaterThan(all.count, 20)
        let verified = all.filter(\.verified)
        XCTAssertEqual(verified.map(\.id), [0x0603_0500])
        XCTAssertTrue(verified[0].isSupported)
    }

    func testAnA7xxIsNamedAndRefused() {
        let found = Chip.matching("0x43050a01")
        XCTAssertEqual(found.map(\.generation), [7])
        XCTAssertFalse(found[0].isSupported)
        XCTAssertTrue(found[0].status.contains("no emitters"))
    }

    func testAndroidNamesAreFound() {
        XCTAssertFalse(Chip.matching("Adreno740v2").isEmpty)
        XCTAssertEqual(Chip.matching("adreno 640").map(\.generation), [6])
        XCTAssertTrue(Chip.matching("").isEmpty)
        XCTAssertTrue(Chip.matching("mali").isEmpty)
    }

    func testABufferOnTheFakeGPU() throws {
        let buffer = try Device.fake().makeBuffer(length: 4096)
        XCTAssertEqual(buffer.contents.count, 4096)
        XCTAssertTrue(buffer.contents.allSatisfy { $0 == 0 })
        buffer.contents[0] = 42
        XCTAssertEqual(buffer.contents[0], 42)
        XCTAssertThrowsError(try Device.fake().makeBuffer(length: 0))
    }
}
