import Darwin

func fail(_ message: String) -> Never {
    fputs("\(message)\n", stderr)
    exit(EXIT_FAILURE)
}

func timestamp() -> String {
    var seconds = time(nil)
    var utc = tm()
    var buffer = [CChar](repeating: 0, count: 21)
    gmtime_r(&seconds, &utc)
    strftime(&buffer, buffer.count, "%Y-%m-%dT%H:%M:%SZ", &utc)
    return String(validatingCString: buffer) ?? ""
}

func pressure() -> String {
    var level: Int32 = 0
    var size = MemoryLayout.size(ofValue: level)
    guard sysctlbyname("kern.memorystatus_vm_pressure_level", &level, &size, nil, 0) == 0 else {
        return ""
    }
    switch level {
    case 1: return "normal"
    case 2: return "warning"
    case 4: return "critical"
    default: return "unknown(\(level))"
    }
}

func systemMemory(_ host: host_t) -> String {
    var vm = vm_statistics64()
    let capacity = MemoryLayout.size(ofValue: vm) / MemoryLayout<integer_t>.stride
    var count = mach_msg_type_number_t(capacity)
    let result = withUnsafeMutablePointer(to: &vm) { pointer in
        pointer.withMemoryRebound(to: integer_t.self, capacity: capacity) {
            host_statistics64(host, HOST_VM_INFO64, $0, &count)
        }
    }
    guard result == KERN_SUCCESS else { return "" }
    let pages = UInt64(vm.active_count) + UInt64(vm.wire_count) + UInt64(vm.compressor_page_count)
    return String(pages * UInt64(getpagesize()))
}

func processUsage(pid: pid_t, expectedStart: UInt64?) -> rusage_info_v4? {
    var usage = rusage_info_v4()
    let result = withUnsafeMutablePointer(to: &usage) { pointer in
        pointer.withMemoryRebound(to: rusage_info_t?.self, capacity: 1) {
            proc_pid_rusage(pid, RUSAGE_INFO_V4, $0)
        }
    }
    if result != 0 {
        let error = errno
        if error == ESRCH && expectedStart != nil { return nil }
        fail("Cannot read PID \(pid): \(String(cString: strerror(error)))")
    }
    if usage.ri_proc_exit_abstime != 0 { return nil }
    if let expectedStart, expectedStart != usage.ri_proc_start_abstime { return nil }
    return usage
}

func sample(pid: pid_t, seconds: UInt32) {
    let host = mach_host_self()
    defer { mach_port_deallocate(mach_task_self_, host) }
    let second: UInt64 = 1_000_000_000
    let start = clock_gettime_nsec_np(CLOCK_MONOTONIC)
    let deadline = start + UInt64(seconds) * second
    var processStart: UInt64?

    while clock_gettime_nsec_np(CLOCK_MONOTONIC) < deadline {
        guard let usage = processUsage(pid: pid, expectedStart: processStart) else { return }
        if processStart == nil {
            processStart = usage.ri_proc_start_abstime
            print("utc,pid,footprint_bytes,lifetime_peak_bytes,pressure,system_active_wired_compressed_bytes")
        }
        let current = usage.ri_phys_footprint
        let peak = usage.ri_lifetime_max_phys_footprint
        print("\(timestamp()),\(pid),\(current),\(peak),\(pressure()),\(systemMemory(host))")
        guard fflush(stdout) == 0, ferror(stdout) == 0 else { fail("Cannot write CSV") }

        // Advance to the next whole tick, skipping any missed during a stall.
        let now = clock_gettime_nsec_np(CLOCK_MONOTONIC)
        guard now < deadline else { return }
        let remaining = second - (now - start) % second
        var delay = timespec(tv_sec: Int(remaining / second), tv_nsec: Int(remaining % second))
        var unslept = timespec()
        while nanosleep(&delay, &unslept) != 0 {
            guard errno == EINTR else { fail("Cannot wait for next sample") }
            delay = unslept
        }
    }
}

let arguments = CommandLine.arguments
guard arguments.count == 3, let pid = pid_t(arguments[1]), pid > 0,
      let seconds = UInt32(arguments[2]), seconds > 0 else {
    fail("Usage: footprint PID MAX_SECONDS (positive integers)")
}
sample(pid: pid, seconds: seconds)
