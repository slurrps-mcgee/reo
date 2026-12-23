using Outbreak.Launcher;

// Folders the launcher makes again and again stay bounded: session logs, game copies and release sources.
internal static class FolderGrowthTests {
    internal static void Run(Action<bool,string> check) {
        string root=Path.Combine(Path.GetTempPath(),"reo-folder-growth-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try {
            string sessions=Path.Combine(root,"sessions");
            for(int i=0;i<45;i++)Directory.CreateDirectory(Path.Combine(sessions,$"20261201-1200{i/60:00}-{i%60:000}"));
            Directory.CreateDirectory(Path.Combine(sessions,"20000101-000000-fixture"));
            Directory.CreateDirectory(Path.Combine(sessions,"notes"));
            File.WriteAllText(Path.Combine(sessions,"readme.txt"),"keep");
            GameSession.PruneSessions(sessions,GameSession.KeptSessions-1);
            var left=Directory.GetDirectories(sessions).Select(Path.GetFileName).ToHashSet();
            check(left.Count(n=>n!.StartsWith("20261201-",StringComparison.Ordinal))==GameSession.KeptSessions-1&&
                  left.Contains("20261201-120000-044")&&!left.Contains("20261201-120000-000"),
                  "Only the newest session logs are kept when a game starts");
            check(left.Contains("20000101-000000-fixture")&&left.Contains("notes")&&File.Exists(Path.Combine(sessions,"readme.txt")),
                  "Session pruning leaves folders and files it did not name");

            string cache=Path.Combine(root,"cache"),source=Path.Combine(root,"source.exe"),library=Path.Combine(root,"runtime.dll");
            File.WriteAllText(source,"synthetic executable");
            Directory.CreateDirectory(Path.Combine(cache,"keep-me"));
            var files=new[]{new GameImageCache.Input(source,"reo_launcher_game.exe"),new GameImageCache.Input(library,"runtime.dll")};
            GameImageCache.Result? newest=null;
            for(int build=0;build<6;build++) {
                File.WriteAllText(library,"runtime v"+build);
                newest=GameImageCache.Prepare(cache,files,default);
            }
            var copies=Directory.GetDirectories(cache).Select(Path.GetFileName).Where(n=>n!.Length==64).ToList();
            check(copies.Count==GameImageCache.KeptImages&&File.Exists(newest!.Image),
                  "Each rebuild keeps only the newest game copies");
            check(Directory.Exists(Path.Combine(cache,"keep-me")),"Game cache pruning leaves folders it did not make");

            string sources=Path.Combine(root,"game-source"),current=Path.Combine(sources,"0123456789abcdef");
            foreach(string name in new[]{"0123456789abcdef","fedcba9876543210","00000000aaaaaaaa","notes","abcdef"})
                Directory.CreateDirectory(Path.Combine(sources,name,"build-linux"));
            SourceGameBuild.RemoveOlderSources(current);
            var kept=Directory.GetDirectories(sources).Select(Path.GetFileName).OrderBy(n=>n,StringComparer.Ordinal).ToArray();
            check(kept.SequenceEqual(new[]{"0123456789abcdef","abcdef","notes"}),
                  "A new release's build removes older game source copies and nothing else: "+string.Join(",",kept));
        } finally {
            string resolved=Path.GetFullPath(root),temporary=Path.GetFullPath(Path.GetTempPath());
            if(!resolved.StartsWith(temporary,StringComparison.OrdinalIgnoreCase))throw new IOException("Unexpected test cleanup path");
            Directory.Delete(resolved,true);
        }
    }
}
