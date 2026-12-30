// swift-tools-version:6.0
// Two uses:
//
// - Runs programs on virtual devices from Xcode: open this folder, choose the
//   scheme of a program and press Run. The same without Xcode: swift run solar.
// - Gives the module IC10 to packages and Xcode projects of your own, see
//   guide/own-project.md.
import Foundation
import PackageDescription

// One line for each program, in C, C++ or Swift. The scheme gets the name of
// the file, with -swift for Swift.
//
// There is no search for files here: Xcode and SwiftPM read this file again
// only when its text changes, so they would not notice a new program.
let programs = [
  "examples/average.cpp",
  "examples/solar.c",
  "examples/thermostat.c",
  "examples/swift/thermostat.swift",
]

// Projects of several chips: folders with a main that plays the world. The scheme
// gets the name of the folder, with -swift for Swift. These lists are separate
// from the one above, because a folder says nothing about its language.
let projects = ["examples/mixer"]
let swiftProjects = ["examples/swift/mixer"]

// The flags of sdk/sim.py. Only for the programs: SwiftPM does not take a version of
// a package if a library in it has such flags.
let flags = ["-ffp-contract=off", "-fsigned-char"]

func target(_ program: String) -> Target {
  var folders = program.split(separator: "/").map(String.init)
  let file = folders.removeLast()
  let parts = file.split(separator: ".").map(String.init)
  let name = parts.dropLast().joined(separator: ".")
  let path = folders.isEmpty ? "." : folders.joined(separator: "/")
  // Only to avoid warnings about the other files of the folder.
  let files = try? FileManager.default.contentsOfDirectory(
    atPath: Context.packageDirectory + "/" + path)
  let exclude = (files ?? []).filter { $0 != file }.sorted()
  if parts.last == "swift" {
    return .executableTarget(
      name: name + "-swift", dependencies: ["IC10"], path: path, exclude: exclude,
      sources: [file],
      // The program keeps its main, but the process starts in the simulator.
      linkerSettings: [.unsafeFlags(["-Xlinker", "-e", "-Xlinker", "_ic10_start"])])
  }
  let include = String(repeating: "../", count: folders.count) + "include"
  return .executableTarget(
    name: name, dependencies: ["IC10Runtime"], path: path, exclude: exclude,
    sources: [file],
    cSettings: [.headerSearchPath(include), .unsafeFlags(flags)],
    cxxSettings: [.headerSearchPath(include), .unsafeFlags(flags)])
}

func cProject(_ path: String) -> Target {
  let include = String(repeating: "../", count: path.split(separator: "/").count) + "include"
  let settings = [CSetting.headerSearchPath(include), .define("IC10_PROJECT"), .unsafeFlags(flags)]
  return .executableTarget(
    name: String(path.split(separator: "/").last!), dependencies: ["IC10Runtime"],
    path: path, exclude: programsIn(path), cSettings: settings,
    cxxSettings: [.headerSearchPath(include), .define("IC10_PROJECT"), .unsafeFlags(flags)])
}

func swiftProject(_ path: String) -> Target {
  .executableTarget(
    name: String(path.split(separator: "/").last!) + "-swift", dependencies: ["IC10"],
    path: path, exclude: programsIn(path),
    // Variables that chips would share are errors, as in sdk/build.py.
    swiftSettings: [.swiftLanguageMode(.v6)])
}

/// Compiled programs, only to avoid warnings about them.
func programsIn(_ path: String) -> [String] {
  let files = try? FileManager.default.contentsOfDirectory(
    atPath: Context.packageDirectory + "/" + path)
  return (files ?? []).filter { $0.hasSuffix(".ic10") }.sorted()
}

let package = Package(
  name: "llvm-ic10",
  products: [.library(name: "IC10", targets: ["IC10"])],
  targets: [
    // The simulator.
    .target(
      name: "IC10Runtime", path: "sdk", exclude: ["swift"], sources: ["runtime.c"],
      publicHeadersPath: ".",
      cSettings: [.headerSearchPath("../include"), .define("IC10_PACKAGE")],
      linkerSettings: [.linkedLibrary("m", .when(platforms: [.linux]))]),
    // The headers for Swift, from sdk/swift/module.modulemap.
    .systemLibrary(name: "IC10Modules", path: "sdk/swift"),
    // import IC10
    .target(
      name: "IC10", dependencies: ["IC10Runtime", "IC10Modules"], path: "sdk/swift",
      exclude: ["module.modulemap"]),
  ] + programs.map(target) + projects.map(cProject) + swiftProjects.map(swiftProject),
  swiftLanguageModes: [.v5])
