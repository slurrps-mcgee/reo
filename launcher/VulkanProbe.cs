using System.Diagnostics;
using System.Globalization;
using System.Runtime.InteropServices;

namespace Outbreak.Launcher;

// Issue #130: the Vulkan loader (vulkan-1.dll) is installed by the Vulkan SDK or
// runtime even when the graphics card has no Vulkan driver, so its presence does
// not mean the GPU renderer can start. Ask the loader for a real device instead.
//
// The probe loads the graphics driver and every implicit Vulkan layer (overlays, capture
// tools). A faulty one can crash the process with an access violation, which .NET cannot
// catch, so the launcher runs the probe in a copy of itself (ChildSwitch) and treats a
// crash or a hang there as "no usable Vulkan": the player can still choose Try anyway.
public static class VulkanProbe {
    public sealed record Result(bool Usable, string Reason);
    public const string ChildSwitch = "--probe-vulkan";
    const int ChildTimeoutMs = 15000;
    static readonly Lazy<Result> result = new(ProbeOutOfProcess, LazyThreadSafetyMode.ExecutionAndPublication);

    // Windows only; other systems keep the loader-file check.
    public static Result Check() => result.Value;
    // The finished result, or null while a background Check is still running.
    public static Result? Cached => result.IsValueCreated ? result.Value : null;

    // The child's entry point (Program.Main): one line, "1|reason" or "0|reason".
    public static int RunChild() {
        var probed = Probe();
        Console.Out.Write((probed.Usable ? "1|" : "0|") + probed.Reason);
        Console.Out.Flush();
        return 0;
    }

    static Result ProbeOutOfProcess() {
        if (!OperatingSystem.IsWindows()) return new(true, "not probed on this system");
        // Only the desktop launcher's Program.Main answers ChildSwitch; other hosts (the
        // test programs) would not, so they probe here as before.
        var entry = System.Reflection.Assembly.GetEntryAssembly();
        if (entry?.GetName().Name != "Outbreak.Launcher") return Probe();
        string? self = Environment.ProcessPath;
        var start = new ProcessStartInfo(self ?? "") {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true };
        // Run through dotnet (development builds): the entry assembly comes first.
        if (self != null && Path.GetFileNameWithoutExtension(self).Equals("dotnet", StringComparison.OrdinalIgnoreCase) &&
            entry.Location is { Length: > 0 } location)
            start.ArgumentList.Add(location);
        start.ArgumentList.Add(ChildSwitch);
        Process? process = null;
        try { if (self != null) process = Process.Start(start); }
        catch (System.ComponentModel.Win32Exception) { }
        // Without a copy of the launcher to run (an unusual host), probe here as before.
        if (process == null) return Probe();
        using (process) {
            var output = process.StandardOutput.ReadToEndAsync();
            _ = process.StandardError.ReadToEndAsync();
            if (!process.WaitForExit(ChildTimeoutMs)) {
                try { process.Kill(true); } catch (Exception error) when (error is InvalidOperationException or
                                                                           System.ComponentModel.Win32Exception) { }
                return new(false, "the Vulkan check did not finish (the graphics driver stopped responding)");
            }
            string line = output.Wait(2000) ? output.Result.Trim() : "";
            if (process.ExitCode == 0 && line.Length > 2 && line[1] == '|' && line[0] is '0' or '1')
                return new(line[0] == '1', line[2..]);
            return new(false, "the Vulkan check crashed (exit code 0x" +
                              process.ExitCode.ToString("X8", CultureInfo.InvariantCulture) + ")");
        }
    }

    static Result Probe() {
        if (!OperatingSystem.IsWindows()) return new(true, "not probed on this system");
        if (!NativeLibrary.TryLoad("vulkan-1.dll", out nint library))
            return new(false, "no Vulkan loader (vulkan-1.dll)");
        try {
            var create = Marshal.GetDelegateForFunctionPointer<CreateInstance>(
                NativeLibrary.GetExport(library, "vkCreateInstance"));
            var enumerate = Marshal.GetDelegateForFunctionPointer<EnumerateDevices>(
                NativeLibrary.GetExport(library, "vkEnumeratePhysicalDevices"));
            var destroy = Marshal.GetDelegateForFunctionPointer<DestroyInstance>(
                NativeLibrary.GetExport(library, "vkDestroyInstance"));
            var info = new InstanceCreateInfo { Type = 1 }; // VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO
            int created = create(ref info, 0, out nint instance);
            if (created != 0 || instance == 0)
                return new(false, "no Vulkan driver (vkCreateInstance returned " + created + ")");
            try {
                uint count = 0;
                int listed = enumerate(instance, ref count, 0);
                return listed == 0 && count > 0
                           ? new(true, count + " Vulkan device(s)")
                           : new(false, "no Vulkan graphics device (vkEnumeratePhysicalDevices returned " + listed + ")");
            } finally { destroy(instance, 0); }
        } catch (Exception error) when (error is EntryPointNotFoundException or SEHException or
                                                 InvalidOperationException or ArgumentException) {
            return new(false, "Vulkan check failed: " + error.Message);
        } finally {
            NativeLibrary.Free(library);
        }
    }

    [StructLayout(LayoutKind.Sequential)]
    struct InstanceCreateInfo {
        public int Type; public nint Next; public uint Flags; public nint ApplicationInfo;
        public uint LayerCount; public nint Layers; public uint ExtensionCount; public nint Extensions;
    }
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    delegate int CreateInstance(ref InstanceCreateInfo info, nint allocator, out nint instance);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    delegate int EnumerateDevices(nint instance, ref uint count, nint devices);
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    delegate void DestroyInstance(nint instance, nint allocator);
}
