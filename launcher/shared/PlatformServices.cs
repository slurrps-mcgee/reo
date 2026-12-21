using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text.Json;

namespace Outbreak.Launcher;

internal static class PlatformServices {
    internal sealed record Runner(string Executable,string Source,string[] Prefix);
    internal static Runner Server(string root) {
        string metadata=Path.Combine(AppContext.BaseDirectory,"platform-services.json");
        if(File.Exists(metadata)) {
            using var doc=JsonDocument.Parse(File.ReadAllText(metadata));
            var server=doc.RootElement.GetProperty("server");
            string Resolve(string key)=>Path.GetFullPath(Path.Combine(AppContext.BaseDirectory,server.GetProperty(key).GetString()!));
            return new(Resolve("executable"),Resolve("source"),["--server-worker"]);
        }
        string source=Path.Combine(root,"build-macos","opensnap-source"),python=Path.Combine(root,"build-macos","launcher-env","bin","python");
        if(File.Exists(python)&&File.Exists(Path.Combine(source,"run.py")))return new(python,source,["-u",Path.Combine(root,"network","server","worker.py"),"--server-worker"]);
        throw new IOException("The bundled server runtime is missing. Build the shared launcher package, including its server tools.");
    }
    internal static string? BundledFfmpeg(string directory) {
        string metadata=Path.Combine(directory,"platform-services.json");
        if(File.Exists(metadata)) {
            using var doc=JsonDocument.Parse(File.ReadAllText(metadata));
            if(doc.RootElement.TryGetProperty("ffmpeg",out var ffmpeg)) {
                string file=Path.GetFullPath(Path.Combine(directory,ffmpeg.GetString()!));
                if(File.Exists(file))return file;
            }
        }
        string tool=Path.Combine(directory,"tools",OperatingSystem.IsWindows()?"ffmpeg.exe":"ffmpeg");
        return File.Exists(tool)?tool:null;
    }
    internal static string Ffmpeg() {
        if(BundledFfmpeg(AppContext.BaseDirectory) is {} bundled)return bundled;
        if(OperatingSystem.IsWindows()) {
            if(BackgroundVideoTool.Cached(Settings.Home) is {} cached)return cached;
        } else {
            foreach(string candidate in new[]{"/opt/homebrew/bin/ffmpeg","/usr/local/bin/ffmpeg","/usr/bin/ffmpeg"})if(File.Exists(candidate))return candidate;
        }
        throw new IOException("Background videos need the bundled FFmpeg tool. Rebuild the launcher package or install FFmpeg.");
    }
    internal static Task<string> PrepareFfmpeg(CancellationToken cancel) {
        cancel.ThrowIfCancellationRequested();
        if(BundledFfmpeg(AppContext.BaseDirectory) is {} bundled)return Task.FromResult(bundled);
        return OperatingSystem.IsWindows()?BackgroundVideoTool.Ensure(Settings.Home,cancel):Task.FromResult(Ffmpeg());
    }
    [DllImport("Reo.Platform",EntryPoint="reo_trash_path")]static extern int TrashMac([MarshalAs(UnmanagedType.LPUTF8Str)]string path);
    // Moves a file or folder to the Recycle Bin (Windows) or the Trash (macOS, Linux). Every failure
    // comes back as an IOException, so callers only need one catch. Microsoft.VisualBasic's
    // SendToRecycleBin is Windows-only: elsewhere it throws PlatformNotSupportedException.
    internal static void Recycle(string path) {
        try {
            if(OperatingSystem.IsWindows()) {
                if(File.Exists(path))
                    Microsoft.VisualBasic.FileIO.FileSystem.DeleteFile(path,
                        Microsoft.VisualBasic.FileIO.UIOption.OnlyErrorDialogs,
                        Microsoft.VisualBasic.FileIO.RecycleOption.SendToRecycleBin,
                        Microsoft.VisualBasic.FileIO.UICancelOption.ThrowException);
                else
                    Microsoft.VisualBasic.FileIO.FileSystem.DeleteDirectory(path,
                        Microsoft.VisualBasic.FileIO.UIOption.OnlyErrorDialogs,
                        Microsoft.VisualBasic.FileIO.RecycleOption.SendToRecycleBin,
                        Microsoft.VisualBasic.FileIO.UICancelOption.ThrowException);
                return;
            }
            Trash(path);
        } catch(Exception error) when(error is PlatformNotSupportedException or System.ComponentModel.Win32Exception or InvalidOperationException) {
            throw new IOException("Could not move it to the "+(OperatingSystem.IsWindows()?"Recycle Bin":"Trash")+": "+error.Message,error);
        }
    }
    internal static void Trash(string path) {
        if(OperatingSystem.IsMacOS()) {
            if(TrashMac(path)==0)throw new IOException("macOS could not move it to the Trash.");
            return;
        }
        Process? process;
        var start=new ProcessStartInfo("gio"){UseShellExecute=false,RedirectStandardError=true};start.ArgumentList.Add("trash");start.ArgumentList.Add("--");start.ArgumentList.Add(path);
        try{process=Process.Start(start);}
        catch(System.ComponentModel.Win32Exception){process=null;}
        if(process==null){TrashFreedesktop(path,null);return;}
        using(process){
            string error=process.StandardError.ReadToEnd();process.WaitForExit();
            if(process.ExitCode!=0)throw new IOException("Could not move it to the Trash: "+error.Trim());
        }
    }
    // The freedesktop.org Trash layout, for Linux desktops without gio: the item goes to
    // <trash>/files and a .trashinfo file in <trash>/info records where it came from, so the
    // desktop's Trash can restore it. A move cannot cross filesystems, so the home trash
    // (<data home>/Trash) only takes items on its own mount; an item elsewhere goes to
    // <mount point>/.Trash-<uid>, as the specification says.
    internal static string TrashFreedesktop(string path,string? trashRoot) {
        string full=Path.GetFullPath(path).TrimEnd(Path.DirectorySeparatorChar);
        if(!File.Exists(full)&&!Directory.Exists(full))throw new IOException("It was already removed.");
        string dataHome=Environment.GetEnvironmentVariable("XDG_DATA_HOME") is {Length:>0} xdg?xdg:
            Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.UserProfile),".local","share");
        var (root,recorded)=trashRoot!=null?(trashRoot,full):TrashLocation(full,Path.GetFullPath(dataHome),MountPoints(),EffectiveUserId);
        string files=Path.Combine(root,"files"),info=Path.Combine(root,"info");
        try {
            // A per-mount trash is shared by its users' folders: keep this one private (0700).
            if(!Directory.Exists(root)&&!OperatingSystem.IsWindows())Directory.CreateDirectory(root,UnixFileMode.UserRead|UnixFileMode.UserWrite|UnixFileMode.UserExecute);
            Directory.CreateDirectory(files);Directory.CreateDirectory(info);
        } catch(UnauthorizedAccessException error) {
            throw new IOException("Could not move it to the Trash: "+root+" cannot be created.",error);
        }
        string name=Path.GetFileName(full),stem=name;
        string infoFile;
        for(int n=2;;n++) {
            infoFile=Path.Combine(info,name+".trashinfo");
            try{using var stream=new FileStream(infoFile,FileMode.CreateNew,FileAccess.Write);
                using var writer=new StreamWriter(stream);
                writer.Write("[Trash Info]\nPath="+Uri.EscapeDataString(recorded).Replace("%2F","/")+"\nDeletionDate="+
                             DateTime.Now.ToString("yyyy-MM-ddTHH:mm:ss",System.Globalization.CultureInfo.InvariantCulture)+"\n");
                break;}
            catch(IOException) when(File.Exists(infoFile)){name=stem+"."+n;}
        }
        string target=Path.Combine(files,name);
        try{if(File.Exists(full))File.Move(full,target);else Directory.Move(full,target);}
        catch{File.Delete(infoFile);throw;}
        return target;
    }
    // Where an item at <full> is trashed, and the path its .trashinfo records: the home
    // trash with the absolute path when both are on one mount, else that mount's
    // .Trash-<uid> with the path relative to the mount point.
    internal static (string Root,string Recorded) TrashLocation(string full,string dataHome,IEnumerable<string> mounts,Func<uint> uid) {
        var list=mounts.ToList();
        string top=MountOf(full,list);
        if(top==MountOf(dataHome,list))return (Path.Combine(dataHome,"Trash"),full);
        return (Path.Combine(top,".Trash-"+uid().ToString(System.Globalization.CultureInfo.InvariantCulture)),Path.GetRelativePath(top,full));
    }
    static string MountOf(string path,IReadOnlyList<string> mounts) {
        string best="/";
        foreach(string entry in mounts) {
            string mount=entry.Length>1?entry.TrimEnd('/'):entry;
            if(mount.Length>best.Length&&(path==mount||path.StartsWith(mount+"/",StringComparison.Ordinal)))best=mount;
        }
        return best;
    }
    static IEnumerable<string> MountPoints() {
        try{return DriveInfo.GetDrives().Select(d=>d.RootDirectory.FullName).ToList();}
        catch(Exception error) when(error is IOException or UnauthorizedAccessException){return ["/"];}
    }
    // The effective user id, from the "Uid:" line of /proc/self/status (real, effective, ...).
    static uint EffectiveUserId() {
        foreach(string line in File.ReadLines("/proc/self/status"))
            if(line.StartsWith("Uid:",StringComparison.Ordinal)) {
                string[] ids=line[4..].Split((char[]?)null,StringSplitOptions.RemoveEmptyEntries);
                if(ids.Length>1&&uint.TryParse(ids[1],System.Globalization.NumberStyles.None,System.Globalization.CultureInfo.InvariantCulture,out uint uid))return uid;
            }
        throw new IOException("Could not move it to the Trash: the user id is unknown.");
    }
}
