using System.Text.Json;
using System.Diagnostics;
namespace Outbreak.Launcher.Desktop;
internal static class IntegrationChecks {
    internal static async Task<int> Run(string[] args) {
        bool service=args.Contains("--service-check");string flag=service?"--service-check":"--runtime-check";
        string root=PlatformPaths.FindRoot(AppContext.BaseDirectory);
        // DIR is optional and receives only report.json; without it the report goes in the shared folder.
        int at=Array.IndexOf(args,flag);
        string? given=at+1<args.Length&&!args[at+1].StartsWith("--",StringComparison.Ordinal)?Path.GetFullPath(args[at+1]):null;
        string shared=Shared(root,given),output=given??shared;
        using var held=Hold(shared);
        RemoveOldFolder(root,given);
        Console.WriteLine("Check folder: "+shared);
        Directory.CreateDirectory(output);File.Delete(Path.Combine(output,"report.json"));
        Reset(Path.Combine(shared,"data"),Kept);Storage.Configure(root,Path.Combine(shared,"data"));
        using var deadline=new CancellationTokenSource(TimeSpan.FromMinutes(4));
        try {
            if(service) {
                using var server=new HostedServer();await server.Start(root,"127.0.0.1",deadline.Token,Settings.Home,32000);
                if(!server.Running)throw new IOException("Four server workers did not start.");
                using var client=new HttpClient(new SocketsHttpHandler{UseProxy=false});
                string username="test"+Guid.NewGuid().ToString("N")[..5],password=Guid.NewGuid().ToString("N")[..15];
                var endpoint=new Uri("http://127.0.0.1:42128/reweb/signup/create_id.html");
                await AutomaticAccount.Register(client,endpoint,username,password,deadline.Token);
                await AutomaticAccount.Register(client,endpoint,username,password,deadline.Token);
                bool rejected=false;try{await AutomaticAccount.Register(client,endpoint,username,"wrongpassword12",deadline.Token);}catch(AccountNameTakenException){rejected=true;}
                if(!rejected)throw new IOException("Server accepted the wrong credential.");
                File.WriteAllText(Path.Combine(output,"report.json"),JsonSerializer.Serialize(new{passed=true,workers=4,registration=true,repeatLogin=true,collisionRejected=true}));return 0;
            }
            var record=PlatformPaths.NativeRecord(root)??throw new IOException("Native game record missing.");
            var settings=new Settings{Exe=record["executable"],Iso=record["iso"],InputDeviceId="keyboard",CoopMode="offline",AntiAliasing=false,GpuMovies=false,LauncherBackgroundMovies=false};
            // The game build's own disc import serves the check (DiscImport.BuildImport): no second copy.
            if(record.TryGetValue("data",out var buildData))settings.ImportedFile1=Path.GetDirectoryName(buildData)!;
            // Opt-in: REO_CHECK_CAMERA=third|first plays the route with the modern camera on.
            string? camera=Environment.GetEnvironmentVariable("REO_CHECK_CAMERA") is "third" or "first" ? Environment.GetEnvironmentVariable("REO_CHECK_CAMERA") : null;
            if(camera!=null){settings.ModernCamera.Enabled=true;settings.ModernCamera.View=camera;}
            // Opt-in: REO_CHECK_FPS=60 plays at the 60 FPS cap (60 Hz game logic).
            if(Environment.GetEnvironmentVariable("REO_CHECK_FPS")=="60")settings.FpsCap=60;
            // Opt-in: REO_CHECK_RESOLUTION=2|4 renders at that internal resolution (frame time studies).
            if(int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_RESOLUTION"),out int resolution))settings.InternalResolution=resolution;
            // Opt-in: REO_CHECK_CAMERA_DISTANCE=N moves the third-person camera out (walls block it more).
            if(int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_CAMERA_DISTANCE"),out int distance))settings.ModernCamera.Distance=distance;
            // Opt-in: REO_CHECK_CHATTER=normal|less|off (partner chatter), REO_CHECK_HUD=1 (every HUD element).
            if(Environment.GetEnvironmentVariable("REO_CHECK_CHATTER") is {} chatter&&Array.IndexOf(Settings.ChatterChoices,chatter)>=0)settings.PartnerChatter=chatter;
            if(Environment.GetEnvironmentVariable("REO_CHECK_HUD")=="1")settings.HudVirus=settings.HudHealth=settings.HudWeapon=true;
            // Opt-in: REO_CHECK_FPS_COUNTER=1 (Graphics > FPS counter, with its frame-time graph).
            if(Environment.GetEnvironmentVariable("REO_CHECK_FPS_COUNTER")=="1")settings.PerformanceOverlay=true;
            // Opt-in: REO_CHECK_PAUSE_ON_FOCUS_LOSS=1 (Game options > Pause when the window loses focus).
            if(Environment.GetEnvironmentVariable("REO_CHECK_PAUSE_ON_FOCUS_LOSS")=="1")settings.PauseOnFocusLoss=true;
            // Opt-in: REO_CHECK_OVERLAY=scanlines|crt|curved-crt|lcd (screen overlay, strength REO_CHECK_OVERLAY_STRENGTH),
            // REO_CHECK_CONTRAST / REO_CHECK_SATURATION in percent (Graphics > Picture screenshots).
            if(Environment.GetEnvironmentVariable("REO_CHECK_OVERLAY") is {} overlay&&Array.IndexOf(Settings.ScreenOverlays,overlay)>=0)settings.ScreenOverlay=overlay;
            if(int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_OVERLAY_STRENGTH"),out int strength))settings.OverlayStrength=strength;
            if(int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_CONTRAST"),out int contrast))settings.Contrast=contrast;
            if(int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_SATURATION"),out int saturation))settings.Saturation=saturation;
            using var controller=new Controller();controller.Configure(settings);
            var game=new GameSession();
            // Opt-in: REO_CHECK_QUIT_GAME=1 picks QUIT GAME on the main menu; the game must close by itself.
            if(Environment.GetEnvironmentVariable("REO_CHECK_QUIT_GAME")=="1")return await QuitGame(root,output,settings,controller,game,deadline.Token);
            try {
                await game.Launch(root,settings,controller,diagnosticRoute:"gameplay",cancel:deadline.Token);
                var clock=Stopwatch.StartNew();bool reached=false;int cameraFrames=0;double outwardStep=0;
                while(game.Running&&clock.Elapsed.TotalSeconds<100) {
                    await Task.Delay(500,deadline.Token);
                    string log=File.ReadAllText(Path.Combine(game.Logs!,"stderr.log"))+File.ReadAllText(Path.Combine(game.Logs!,"stdout.log"));
                    if(log.Contains("[TEST-ROUTE] reached gameplay")){reached=true;break;}
                }
                if(reached&&camera!=null) {
                    // Keep playing a little: the camera runs every gameplay frame. REO_CHECK_PLAY_SECONDS
                    // (10-120) plays longer, for scripted input past the opening scene.
                    int play=int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_PLAY_SECONDS"),out int seconds)?Math.Clamp(seconds,10,120):10;
                    await Task.Delay(play*1000,deadline.Token);
                    string log=File.ReadAllText(Path.Combine(game.Logs!,"stderr.log"))+File.ReadAllText(Path.Combine(game.Logs!,"stdout.log"));
                    if(!log.Contains("[NATIVE-ROOM-CAMERA] installed mode=1"))throw new IOException("Modern camera was not installed. Inspect "+game.Logs);
                    if(!game.Running)throw new IOException("Game stopped during gameplay with the modern camera. Inspect "+game.Logs);
                    (cameraFrames,outwardStep)=CameraSmoothness(log);
                    if(cameraFrames<100)throw new IOException("Modern camera traced "+cameraFrames+" frames. Inspect "+game.Logs);
                    // Aiming, walls and view changes glide: the camera never jumps away from the character.
                    if(outwardStep>=40)throw new IOException($"Modern camera jumped {outwardStep:0.0} units away from the character in one frame. Inspect "+game.Logs);
                }
                // Fixed camera: REO_CHECK_PLAY_SECONDS (10-120) keeps playing too (scripted input),
                // and the game must still be running.
                if(reached&&camera==null&&int.TryParse(Environment.GetEnvironmentVariable("REO_CHECK_PLAY_SECONDS"),out int fixedSeconds)) {
                    await Task.Delay(Math.Clamp(fixedSeconds,10,120)*1000,deadline.Token);
                    if(!game.Running)throw new IOException("Game stopped during gameplay with the fixed camera. Inspect "+game.Logs);
                }
                if(game.Process is {} process)await PlatformRuntime.Stop(process);
                if(!reached)throw new IOException("Common GameSession did not reach gameplay. Inspect "+game.Logs);
                File.WriteAllText(Path.Combine(output,"report.json"),JsonSerializer.Serialize(new{passed=true,reachedGameplay=true,camera=camera??"fixed",cameraFrames,largestOutwardStep=Math.Round(outwardStep,1),logs=game.Logs,executable=game.Process!.StartInfo.FileName,exitCode=game.Process.ExitCode}));return 0;
            }finally{if(game.Process is {} process&&!process.HasExited)await PlatformRuntime.Stop(process);}
        }catch(Exception error){File.WriteAllText(Path.Combine(output,"report.json"),JsonSerializer.Serialize(new{passed=false,error=error.Message,utc=DateTime.UtcNow}));throw;}finally{Storage.Close();}
    }
    // Every runtime, service and headless check keeps its data in tmp/checks in the checkout,
    // ignored by git: report.json, the last check's session logs and screenshots, and what is slow
    // to make again (Kept). A git worktree uses its main checkout's folder, so a checkout and its
    // worktrees share one folder and run one check at a time (Hold), as they share one disc copy
    // (build.py disc_imports). Checks used to write under build-<os>/, which grew by gigabytes (a
    // new data folder with a disc copy for every report folder). The game plays from the build's
    // disc copy.
    internal static string Folder(string root)=>Path.Combine(PlatformPaths.MainCheckout(root),"tmp","checks");
    // Kept between checks: what is slow to make again. Session logs and screenshots are the last
    // check's only.
    static readonly string[] Kept={"imports","game-cache","tools","toolchains","server-python","server-python-runtime"};
    // Folder(root), or DIR where the checkout cannot be written (a launcher started from its
    // read-only AppImage). tmp/.gitignore keeps the folder out of git on any branch, also one older
    // than the /tmp/ line in .gitignore.
    internal static string Shared(string root,string? given) {
        string folder=Folder(root);
        try {
            Directory.CreateDirectory(folder);
            string ignore=Path.Combine(Path.GetDirectoryName(folder)!,".gitignore");
            if(Path.Exists(Path.Combine(PlatformPaths.MainCheckout(root),".git"))&&!File.Exists(ignore))File.WriteAllText(ignore,"*\n");
            return folder;
        }
        catch(Exception error) when(given!=null&&error is IOException or UnauthorizedAccessException){return given;}
    }
    // build-<os>/checks, where checks kept their data before (PR #31): removed, unless DIR is in it.
    internal static void RemoveOldFolder(string root,string? given) {
        string old=Path.Combine(root,OperatingSystem.IsWindows()?"build-windows":OperatingSystem.IsMacOS()?"build-macos":"build-linux","checks");
        if(!Directory.Exists(old)||given!=null&&(given+Path.DirectorySeparatorChar).StartsWith(old+Path.DirectorySeparatorChar,StringComparison.Ordinal))return;
        try{Directory.Delete(old,true);Console.WriteLine("Removed the old check folder "+old);}
        catch(Exception error) when(error is IOException or UnauthorizedAccessException){}
    }
    // headless-<process id> folders of headless checks that have ended.
    internal static void RemoveFinishedHeadless(string checks) {
        foreach(var folder in new DirectoryInfo(checks).EnumerateDirectories("headless-*")) {
            if(!int.TryParse(folder.Name["headless-".Length..],out int id)||id==Environment.ProcessId)continue;
            try{using var process=Process.GetProcessById(id);if(!process.HasExited)continue;}
            catch(Exception error) when(error is ArgumentException or InvalidOperationException){}
            try{folder.Delete(true);}catch(Exception error) when(error is IOException or UnauthorizedAccessException){}
        }
    }
    // One check at a time (runtime, service or headless disc build): they share this folder, and two
    // games at once double the memory.
    internal static FileStream Hold(string shared) {
        Directory.CreateDirectory(shared);
        try{return new FileStream(Path.Combine(shared,"checks.lock"),FileMode.OpenOrCreate,FileAccess.ReadWrite,FileShare.None);}
        catch(IOException){throw new IOException("Another check is using "+shared+". Wait for it to finish, then start again.");}
    }
    // Each check starts from a clean state: a fresh memory card, settings, server state and working
    // folder (where REO_GPU_SHOT_EVERY_SECONDS screenshots land). Only the kept names stay.
    internal static void Reset(string data,params string[] kept) {
        if(!Directory.Exists(data))return;
        foreach(var entry in new DirectoryInfo(data).EnumerateFileSystemInfos()) {
            if(Array.IndexOf(kept,entry.Name)>=0)continue;
            if(entry is DirectoryInfo folder&&folder.LinkTarget==null)folder.Delete(true);else entry.Delete();
        }
    }
    // Main menu > QUIT GAME (reo_main_menu_quit.cpp): the route moves to the row and confirms, and the
    // game must end on its own, cleanly, within 30 seconds.
    static async Task<int> QuitGame(string root,string output,Settings settings,Controller controller,GameSession game,CancellationToken cancel) {
        try {
            await game.Launch(root,settings,controller,diagnosticRoute:"quit-game",cancel:cancel);
            string Log()=>File.ReadAllText(Path.Combine(game.Logs!,"stderr.log"))+File.ReadAllText(Path.Combine(game.Logs!,"stdout.log"));
            var clock=Stopwatch.StartNew();
            while(game.Running&&clock.Elapsed.TotalSeconds<100&&!Log().Contains("[QUIT-GAME] quit chosen"))await Task.Delay(500,cancel);
            if(!Log().Contains("[QUIT-GAME] quit chosen"))throw new IOException("QUIT GAME was not chosen on the main menu. Inspect "+game.Logs);
            var chosen=Stopwatch.StartNew();
            while(game.Running&&chosen.Elapsed.TotalSeconds<30)await Task.Delay(250,cancel);
            if(game.Running)throw new IOException("The game was still running 30 s after QUIT GAME. Inspect "+game.Logs);
            int exit=game.Process?.ExitCode??-1;
            if(exit!=0)throw new IOException($"The game ended with exit code {exit} after QUIT GAME. Inspect "+game.Logs);
            File.WriteAllText(Path.Combine(output,"report.json"),JsonSerializer.Serialize(new{passed=true,quitGame=true,secondsToClose=Math.Round(chosen.Elapsed.TotalSeconds,1),logs=game.Logs}));
            return 0;
        }finally{if(game.Process is {} process&&!process.HasExited)await PlatformRuntime.Stop(process);}
    }
    // Per-update camera trace (REO_CAMERA_TPS_LOG=frames): frames traced and the largest
    // one-update increase of the eye's distance from the follow pivot.
    internal static (int frames,double outward) CameraSmoothness(string log) {
        int frames=0;double outward=0,previous=-1;long last=-2;
        foreach(var line in log.Split('\n')) {
            int at=line.IndexOf("[NATIVE-ROOM-CAMERA-TPS-FRAME]",StringComparison.Ordinal);if(at<0)continue;
            var fields=line[at..].Split(' ').Select(f=>f.Split('=',2)).Where(f=>f.Length==2).ToDictionary(f=>f[0],f=>f[1]);
            if(!fields.TryGetValue("f",out var f)||!long.TryParse(f,out long frame)||!fields.TryGetValue("eye",out var eye)||!fields.TryGetValue("pivot",out var pivot))continue;
            double[] e=eye.Split(',').Select(x=>double.Parse(x,System.Globalization.CultureInfo.InvariantCulture)).ToArray(),
                     p=pivot.Split(',').Select(x=>double.Parse(x,System.Globalization.CultureInfo.InvariantCulture)).ToArray();
            double length=Math.Sqrt((e[0]-p[0])*(e[0]-p[0])+(e[1]-p[1])*(e[1]-p[1])+(e[2]-p[2])*(e[2]-p[2]));
            // snap=1: the camera starts again after a scene (or a view switch) where the game left it.
            if(frame==last+1&&previous>=0&&!line.Contains(" first=1",StringComparison.Ordinal)&&!line.Contains(" snap=1",StringComparison.Ordinal))outward=Math.Max(outward,length-previous);
            previous=length;last=frame;frames++;
        }
        return (frames,outward);
    }
}
