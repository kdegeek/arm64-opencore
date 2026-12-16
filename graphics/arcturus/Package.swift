// swift-tools-version:5.9
// The Arcturus Engine for Swift: ArcturusKit (the engine's C interface, in Swift's types) and the tool `arcturus`.
//
//   swift run arcturus chips            every Adreno of the engine's table and what it waits for
//   swift run arcturus find 740         the rows that match a name or a chip id
//   swift test                          the package's own tests (the engine's are `make test`)
//
// The engine is built here without Mesa and with the fake GPU, so it runs on a computer: nothing here needs a phone.
import PackageDescription

let package = Package(
    name: "ArcturusKit",
    platforms: [.macOS(.v13), .iOS(.v16)],
    products: [
        .library(name: "ArcturusKit", targets: ["ArcturusKit"]),
        .executable(name: "arcturus", targets: ["arcturus"]),
    ],
    targets: [
        .target(
            name: "CArcturus",
            path: ".",
            sources: [
                "src/pm4.cpp", "src/gpu.cpp", "src/command.cpp", "src/compute.cpp", "src/texture.cpp", "src/render.cpp",
                "src/link.cpp", "src/compiler.cpp", "src/metallib.cpp", "src/c_api.cpp", "src/fake_gpu.cpp",
            ],
            publicHeadersPath: "include"
        ),
        .target(name: "ArcturusKit", dependencies: ["CArcturus"]),
        .executableTarget(name: "arcturus", dependencies: ["ArcturusKit"]),
        .testTarget(name: "ArcturusKitTests", dependencies: ["ArcturusKit"]),
    ],
    cxxLanguageStandard: .cxx17
)
