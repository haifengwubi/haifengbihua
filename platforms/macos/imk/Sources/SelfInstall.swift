// 海峰笔画：双击安装。
//
// 系统只从 ~/Library/Input Methods 和 /Library/Input Methods 启动输入法。程序若是从别处（例如解压在
// “下载”文件夹里）被双击打开，就不当输入法运行，而是把自己装进 ~/Library/Input Methods：
//   1. 问一句要不要安装；
//   2. 停掉正在运行的旧版，复制过去，去掉“来自互联网”的隔离标记；
//   3. 用装好的那一份运行 --install，向系统注册、启用并切换到“海峰笔画”；
//   4. 弹窗告知结果。
// 只装到当前用户名下，不需要管理员权限。命令行 --self-install 做同样的事，但不弹窗，供构建时检查。

import Cocoa

private let selfInstallBundleID = Bundle.main.bundleIdentifier ?? "com.haifengbihua.inputmethod.HaifengBihua"

/// 当前用户的输入法文件夹 ~/Library/Input Methods。
func userInputMethodsFolder() -> URL {
    FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Input Methods", isDirectory: true)
}

/// 正在运行的这一份是否就在输入法文件夹里。
func runningFromInputMethodsFolder() -> Bool {
    let here = Bundle.main.bundleURL.deletingLastPathComponent().resolvingSymlinksInPath().standardizedFileURL.path
    let user = userInputMethodsFolder().resolvingSymlinksInPath().standardizedFileURL.path
    return here == user || here == "/Library/Input Methods"
}

/// 运行一个程序，等它结束，返回退出码和输出。
@discardableResult
private func runTool(_ path: String, _ arguments: [String]) -> (status: Int32, output: String) {
    let process = Process()
    process.executableURL = URL(fileURLWithPath: path)
    process.arguments = arguments
    let pipe = Pipe()
    process.standardOutput = pipe
    process.standardError = pipe
    do {
        try process.run()
    } catch {
        return (-1, "无法运行 \(path)：\(error.localizedDescription)")
    }
    let data = pipe.fileHandleForReading.readDataToEndOfFile()
    process.waitUntilExit()
    return (process.terminationStatus, String(decoding: data, as: UTF8.self))
}

private func versionString() -> String {
    Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? ""
}

private func showAlert(_ title: String, _ text: String, style: NSAlert.Style, buttons: [String]) -> NSApplication.ModalResponse {
    let app = NSApplication.shared
    app.setActivationPolicy(.accessory)
    app.activate(ignoringOtherApps: true)
    let alert = NSAlert()
    alert.messageText = title
    alert.informativeText = text
    alert.alertStyle = style
    for button in buttons { alert.addButton(withTitle: button) }
    return alert.runModal()
}

/// 把正在运行的这一份装进 ~/Library/Input Methods 并注册。interactive 为真时先问一句，最后弹窗告知结果。
func selfInstall(interactive: Bool) -> Int32 {
    let folder = userInputMethodsFolder()
    let target = folder.appendingPathComponent("HaifengBihua.app", isDirectory: true)
    if interactive {
        let answer = showAlert("安装海峰笔画 \(versionString())？",
                           "装到你自己的账户下（~/Library/Input Methods），不需要管理员密码。已装有旧版的，会换成这一版，设置和调频记录都保留。",
                           style: .informational, buttons: ["安装", "取消"])
        if answer != .alertFirstButtonReturn { return 1 }
    }

    var problem: String?
    var detail = ""
    let fm = FileManager.default
    do {
        try fm.createDirectory(at: folder, withIntermediateDirectories: true)
        // 停掉正在运行的旧版（不含自己），免得它还用着旧的程序和码表；系统要用时会重新启动新版
        let me = ProcessInfo.processInfo.processIdentifier
        for app in NSRunningApplication.runningApplications(withBundleIdentifier: selfInstallBundleID) where app.processIdentifier != me {
            app.forceTerminate()
        }
        Thread.sleep(forTimeInterval: 0.5)
        if fm.fileExists(atPath: target.path) {
            try fm.removeItem(at: target)
        }
        try fm.copyItem(at: Bundle.main.bundleURL, to: target)
    } catch {
        problem = "复制到 \(folder.path) 时出错：\(error.localizedDescription)"
    }
    if problem == nil {
        runTool("/usr/bin/xattr", ["-dr", "com.apple.quarantine", target.path])
        let result = runTool(target.appendingPathComponent("Contents/MacOS/HaifengBihua").path, ["--install"])
        detail = result.output.trimmingCharacters(in: .whitespacesAndNewlines)
        if result.status != 0 {
            problem = "向系统注册时出错（退出码 \(result.status)）。"
        }
    }

    print("安装到：\(target.path)")
    if !detail.isEmpty { print(detail) }
    if let problem = problem { print(problem) }

    if interactive {
        if let problem = problem {
            let tail = detail.split(separator: "\n").suffix(4).joined(separator: "\n")
            _ = showAlert("海峰笔画没有装好", problem + (tail.isEmpty ? "" : "\n\n" + tail)
                        + "\n\n也可以在“终端”里运行程序包里的 Contents/MacOS/HaifengBihua --self-install。",
                      style: .warning, buttons: ["好"])
        } else {
            _ = showAlert("海峰笔画已装好",
                      "在菜单栏的输入法菜单里选“海峰笔画”；简化码、全息码和键位在“海峰笔画设置…”里选。\n\n"
                        + "如果输入法菜单里还没有，请注销后重新登录一次。\n\n"
                        + "这份用来安装的“海峰笔画”可以删掉了，装好的那份在 ~/Library/Input Methods 里。",
                      style: .informational, buttons: ["好"])
        }
    }
    return problem == nil ? 0 : 1
}
