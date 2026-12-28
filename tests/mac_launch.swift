// Smoke test an extracted .app via Launch Services, including the GUI event loop.
import AppKit
import Foundation

let bundle = URL(fileURLWithPath: CommandLine.arguments[1]).standardizedFileURL
let configuration = NSWorkspace.OpenConfiguration()
configuration.createsNewApplicationInstance = true
configuration.activates = false
var app: NSRunningApplication?
var ready = false
let expiry = Date().addingTimeInterval(40)
NSWorkspace.shared.openApplication(at: bundle, configuration: configuration) { launched, error in
    guard let launched = launched else {
        print("Launch Services failed: \(String(describing: error))")
        exit(1)
    }
    app = launched
}
while Date() < expiry {
    RunLoop.current.run(until: Date().addingTimeInterval(0.25))
    guard let running = app else { continue }
    if running.isTerminated {
        print("Giro terminated during startup")
        exit(1)
    }
    guard running.isFinishedLaunching else { continue }
    let info = CGWindowListCopyWindowInfo(.optionAll, kCGNullWindowID) as? [[String: Any]] ?? []
    let visible = info.contains { item in
        guard let pid = item["kCGWindowOwnerPID"] as? Int, pid == Int(running.processIdentifier),
              let layer = item["kCGWindowLayer"] as? Int, layer == 0,
              let bounds = item["kCGWindowBounds"] as? [String: Any],
              let width = bounds["Width"] as? NSNumber, let height = bounds["Height"] as? NSNumber
        else { return false }
        return width.intValue >= 600 && height.intValue >= 400
    }
    if visible && ready {
        print("Giro started with a main window (pid \(running.processIdentifier))")
        running.terminate()
        exit(0)
    }
    ready = visible
}
app?.terminate()
print("No Giro main window appeared in 40 seconds")
exit(1)
