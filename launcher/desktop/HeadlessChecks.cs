using Avalonia;
using Avalonia.Headless;
using Avalonia.Threading;
using Avalonia.Media.Imaging;
using Avalonia.Controls;
using Avalonia.Controls.Primitives;
using Avalonia.Interactivity;
using Avalonia.VisualTree;
using System.Text.Json;
using System.Diagnostics;
using Outbreak.Launcher.Desktop.Controls;

namespace Outbreak.Launcher.Desktop;

internal static class HeadlessChecks {
    public static int Run(string[] args) {
        string output=args[Array.IndexOf(args,"--headless-check")+1];
        Directory.CreateDirectory(output);File.Delete(Path.Combine(output,"report.json"));
        AppBuilder.Configure<App>().UseHeadless(new AvaloniaHeadlessPlatformOptions{UseHeadlessDrawing=false}).UseSkia().SetupWithoutStarting();
        // The launcher's data for the check lives in the check folder, tmp/checks (IntegrationChecks.Folder),
        // not in DIR, which receives only report.json and the screenshots. REO_CHECK_ISO_FILE1 builds the
        // game from the disc: that run holds the check lock and keeps headless-data, emptied each time
        // but for the disc import. Other runs use headless-<process id>, removed by a later run.
        string checkFolder=IntegrationChecks.Shared(PlatformPaths.FindRoot(AppContext.BaseDirectory),Path.GetFullPath(output));
        bool disc=Environment.GetEnvironmentVariable("REO_CHECK_ISO_FILE1") is {Length:>0};
        using var checkLock=disc?IntegrationChecks.Hold(checkFolder):null;
        string dataHome=Path.Combine(checkFolder,disc?"headless-data":"headless-"+Environment.ProcessId);
        if(disc)IntegrationChecks.Reset(dataHome,"imports");else IntegrationChecks.RemoveFinishedHeadless(checkFolder);
        Storage.Configure(PlatformPaths.FindRoot(AppContext.BaseDirectory),dataHome);
        Task.Run(()=>Storage.Initialize(PlatformPaths.FindRoot(AppContext.BaseDirectory),false,null,default,false)).GetAwaiter().GetResult();
                var window=new MainWindow(["--data-home",dataHome,"--static-capture"]);
        window.Show();Dispatcher.UIThread.RunJobs();
        var deadline=Stopwatch.StartNew();
        while(deadline.Elapsed.TotalSeconds<60&&(!window.IsLoaded||!window.ArtworkLoad.IsCompleted||deadline.Elapsed.TotalSeconds<1)){Dispatcher.UIThread.RunJobs();Thread.Sleep(10);}
        int checks=0;
        void Check(bool condition,string why){if(!condition)throw new IOException(why);checks++;}
        T Control<T>(string name) where T:Avalonia.Controls.Control=>window.FindControl<T>(name)??throw new IOException("Missing RC1 control: "+name);
        window.ShowPage("Controller");Dispatcher.UIThread.RunJobs();
        var input=Control<ComboBox>("InputDevicePicker");
        input.SelectedItem=input.Items.OfType<InputDevice>().First(d=>d.Kind=="keyboard");
        Dispatcher.UIThread.RunJobs();
        Check(Control<StackPanel>("KeyboardStickBindingsPanel").IsVisible &&
              Control<UniformGrid>("KeyboardStickBindings").Children.Count==4,
              "The common launcher lost the RC2 keyboard voice-command bindings.");
        var up=window.GetVisualDescendants().OfType<Button>().First(b=>b.Tag as string=="Up");
        up.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Check(Control<Grid>("CapturePanel").IsVisible,"Keyboard remapping did not enter capture mode.");
        up.Focus();
        window.KeyPress(Key.Up,RawInputModifiers.None,PhysicalKey.ArrowUp,null);
        Dispatcher.UIThread.RunJobs();
        Check(window.settings.Keyboard["Up"]==38 && window.settings.Keyboard["CameraUp"]==0,
              $"Remapping movement to an arrow did not release its old voice command (Up={window.settings.Keyboard["Up"]}, CameraUp={window.settings.Keyboard["CameraUp"]}, capture={Control<TextBlock>("CaptureHint").Text}).");
        window.KeyRelease(Key.Up,RawInputModifiers.None,PhysicalKey.ArrowUp,null);
        Dispatcher.UIThread.RunJobs();
        Check(InputMapping.Keyboard(window.settings.Keyboard,k=>k==38)==new Pad(1),
              "Keyboard movement must send only the digital D-pad after remapping.");
        Control<Button>("ResetBindingsButton").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        // Controls > Camera: tab, mode, sliders reach settings and the game environment.
        Control<Button>("ModernCameraTab").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Dispatcher.UIThread.RunJobs();
        Check(Control<StackPanel>("ModernCameraPanel").IsVisible && !Control<StackPanel>("InputBindingsPanel").IsVisible,
              "Modern camera tab does not show its panel.");
        Check(!window.settings.ModernCamera.Enabled && Control<ComboBox>("ModernCameraMode").SelectedIndex==0 &&
              !Control<Slider>("ModernCameraDistance").IsEnabled,
              "The camera must start Fixed with its options disabled.");
        Control<ComboBox>("ModernCameraMode").SelectedIndex=2;
        Dispatcher.UIThread.RunJobs();
        Check(window.settings.ModernCamera is {Enabled:true,View:"first",Mode:"first"} &&
              ModernCamera.Environment(window.settings.ModernCamera)["REO_CAMERA_VIEW"]=="first",
              "Choosing First person does not reach saved settings and the game environment.");
        Control<ComboBox>("ModernCameraMode").SelectedIndex=0;
        Dispatcher.UIThread.RunJobs();
        Check(window.settings.ModernCamera is {Enabled:false,View:"first"} && ModernCamera.Environment(window.settings.ModernCamera).Count==0 &&
              !Control<Slider>("ModernCameraDistance").IsEnabled,
              "Choosing Fixed must use the original camera and keep the last modern view.");
        Control<ComboBox>("ModernCameraMode").SelectedIndex=1;
        Dispatcher.UIThread.RunJobs();
        Control<Slider>("ModernCameraDistance").Value=420;
        Control<Slider>("ModernCameraShoulder").Value=50;
        Control<ComboBox>("ModernCameraSide").SelectedIndex=1;
        Control<CheckBox>("ModernCameraInvert").IsChecked=true;
        Dispatcher.UIThread.RunJobs();
        var camera=window.settings.ModernCamera;
        Check(camera.Enabled && camera.Distance==420 && camera.Shoulder==50 && camera.ShoulderSide=="left" && camera.InvertY &&
              Control<Slider>("ModernCameraDistance").IsEnabled,
              "Modern camera controls do not reach saved settings.");
        Check(ModernCamera.Environment(camera)["REO_CAMERA_TPS"].StartsWith("distance=420,side=-50,") &&
              Control<TextBlock>("ModernCameraDistanceLabel").Text=="Distance: 420",
              "Modern camera settings do not reach the game environment or labels.");
        Control<Button>("ModernCameraResetButton").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Dispatcher.UIThread.RunJobs();
        Check(window.settings.ModernCamera is {Mode:"third",Distance:170,Shoulder:45,InvertY:false},
              "Resetting camera settings must keep the camera mode and restore defaults.");
        Control<ComboBox>("ModernCameraMode").SelectedIndex=0;
        Control<Button>("BindingsTab").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Dispatcher.UIThread.RunJobs();
        Check(!Control<StackPanel>("ModernCameraPanel").IsVisible && Control<StackPanel>("InputBindingsPanel").IsVisible,
              "Returning to Button map must hide the modern camera panel.");
        window.ShowPage("Graphics");Dispatcher.UIThread.RunJobs();
        window.CheckMovieDecoderSettings(Check);
        var sync = Control<ComboBox>("VSync");
        Check(sync.SelectedIndex == 0, "Existing settings must default VSync to On.");
        foreach (var (index, mode) in new[] { (1, "off"), (2, "adaptive"), (0, "on") }) {
            sync.SelectedIndex = index;
            Check(window.settings.ResolvedVSync == mode &&
                      Settings.Load(window.root).ResolvedVSync == mode,
                  "VSync selection did not persist: " + mode);
        }
        var resolution=Control<ComboBox>("InternalResolution");resolution.IsDropDownOpen=true;Dispatcher.UIThread.RunJobs();
        Check(resolution.GetRealizedContainers().Any(),"Dropdown does not populate RC1 choices.");resolution.IsDropDownOpen=false;
        Control<ComboBox>("InternalResolution").SelectedIndex=2;
        Check(window.settings.InternalResolution==4,"Resolution selector does not reach shared settings.");
        Control<ComboBox>("Filter").SelectedIndex=3;Control<ComboBox>("Sharpening").SelectedIndex=2;Control<ComboBox>("Dithering").SelectedIndex=1;
        Check(window.settings.ResolvedImageScaling=="lanczos"&&window.settings.ResolvedSharpening==4&&!window.settings.Dithering&&
              Settings.Load(window.root).ResolvedImageScaling=="lanczos","Image scaling, sharpening and dithering do not reach shared settings.");
        Check(Control<ComboBox>("PreviewTexturePack").ItemCount>=1,"The Graphics preview lost its texture pack choice.");
        Control<ComboBox>("Filter").SelectedIndex=0;Control<ComboBox>("Sharpening").SelectedIndex=0;Control<ComboBox>("Dithering").SelectedIndex=0;
        window.ShowPage("TexturePacks");Dispatcher.UIThread.RunJobs();
        Check(Control<StackPanel>("PageTexturePacks").IsVisible&&Control<StackPanel>("TexturePackList").Children.Count>0&&
              Control<Button>("ImportTexturePackButton").IsEffectivelyVisible,"The Texture packs page does not list packs or offer import.");
        window.ShowPage("Graphics");Dispatcher.UIThread.RunJobs();
        window.CheckMovieDecoderSettings(Check);
        window.ShowPage("Audio");Dispatcher.UIThread.RunJobs();
        var music=Control<Slider>("MusicVolume");
        var track=music.GetVisualDescendants().OfType<Track>().First();track.Value=37;
        Check(music.Value==37,"Dragging the audio track does not update its slider.");
        Dispatcher.UIThread.RunJobs();
        Check(track.Orientation==Avalonia.Layout.Orientation.Horizontal&&track.DecreaseButton!.Bounds.Width>0&&track.DecreaseButton.Bounds.Height>0,"Slider fill track is not laid out horizontally.");
        Check(window.settings.MusicVolume==37,"Audio slider does not reach shared settings.");
        Control<CheckBox>("Fullscreen").IsChecked=true;
        Check(window.settings.Fullscreen&&!Control<ComboBox>("WindowSize").IsEnabled,"Fullscreen toggle does not update window controls.");
        Control<ListBox>("GameCasePicker").SelectedIndex=1;
        Check(window.settings.Game.Id=="file2"&&Control<ListBox>("GamePicker").SelectedIndex==1,"Case and disc selectors lost synchronization.");
        Control<ListBox>("GamePicker").SelectedIndex=0;
        Check(window.settings.Game.Id=="file1"&&Control<ListBox>("GameCasePicker").SelectedIndex==0,"Disc selection does not update the case.");
        Control<ComboBox>("InternalResolution").SelectedIndex=0;Control<Slider>("MusicVolume").Value=100;Control<CheckBox>("Fullscreen").IsChecked=false;
        bool installed=DiscImport.Ready(window.settings,"file1")||DiscImport.Ready(window.settings,"file2");
        Check(Control<Button>("NavGraphics").IsEnabled==installed,"RC1 game pages must wait for an installed game.");
        Control<Button>("NavSetup").RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
        Check(Control<Control>("PageSetup").IsVisible&&!Control<Control>("PagePlay").IsVisible,"RC1 navigation command is not connected.");
        window.settings.Save();
        Check(Settings.Load(window.root).MusicVolume==100,"Settings cannot round-trip on this OS.");
        window.ShowPage("Developer");Dispatcher.UIThread.RunJobs();
        var slowdowns=Control<CheckBox>("DevSlowdowns");
        Check(!window.settings.Developer.RecordSlowdowns,"Slowdown recording must be off by default.");
        slowdowns.IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.Developer.RecordSlowdowns&&Settings.Load(window.root).Developer.RecordSlowdowns,"Slowdown recording toggle must reach persisted settings.");
        var sensitive=Control<CheckBox>("DevStrictSlowdowns");
        Check(sensitive.IsEnabled&&!window.settings.Developer.StrictSlowdowns,"Sensitive detection must be opt-in and available when recording is enabled.");
        sensitive.IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.Developer.StrictSlowdowns&&Settings.Load(window.root).Developer.StrictSlowdowns,"Sensitive detection must persist for the next launch.");
        Check(!Control<Button>("MarkPerformanceProblem").IsEnabled&&Control<TextBlock>("PerformanceRecordingStatus").Text!.Contains("Not recording"),"A saved option must not claim an active recorder or enable manual capture before launch.");
        sensitive.IsChecked=false;slowdowns.IsChecked=false;Dispatcher.UIThread.RunJobs();
        string fixture=Path.Combine(Settings.Home,"sessions","20000101-000000-fixture");Directory.CreateDirectory(fixture);
        File.WriteAllText(Path.Combine(fixture,"stderr.log"),"Shared launcher log fixture.\n");File.WriteAllText(Path.Combine(fixture,"stdout.log"),"Shared launcher output fixture.\n");
        window.ShowPage("Logs");Dispatcher.UIThread.RunJobs();
        Check(!Control<Control>("LogEmpty").IsVisible&&Control<TextBox>("DebugLog").Text!.Contains("log fixture"),"Session debug log is not displayed.");
        Control<ComboBox>("LogStreamPicker").SelectedIndex=1;
        Check(Control<TextBox>("DebugLog").Text!.Contains("output fixture"),"Session output selector does not switch logs.");
        foreach(string page in new[]{"Play","Graphics","Audio","GameOptions","Controller","Saves","Coop","Mods","Cheats","TexturePacks","Setup","Launcher","Logs","Developer"}) {
            window.ShowPage(page);Dispatcher.UIThread.RunJobs();
            Check(Control<Control>("Page"+page).IsVisible,"Page is hidden: "+page);
            Check(window.GetVisualDescendants().OfType<Avalonia.Controls.Control>().All(c=>double.IsFinite(c.Bounds.Width)&&double.IsFinite(c.Bounds.Height)),"Invalid control bounds: "+page);
            using var bitmap=window.CaptureRenderedFrame();Check(bitmap!=null,"Page did not render: "+page);bitmap!.Save(Path.Combine(output,page+".png"));
        }
        // Controls > Button map: the guide follows the Control layout (ControlLayout.Buttons/Moves/Specials).
        // The camera decides the layouts on offer: Fixed offers Original and Hybrid, Third and First
        // person only Modern (ControlLayout.Offered), selected for them.
        window.ShowPage("Controller");Dispatcher.UIThread.RunJobs();
        var layoutPicker=Control<ComboBox>("ControlLayoutPicker");var cameraMode=Control<ComboBox>("ModernCameraMode");
        int savedCamera=cameraMode.SelectedIndex;string? savedFixed=window.settings.FixedCameraLayout;
        cameraMode.SelectedIndex=0;Dispatcher.UIThread.RunJobs();int savedLayout=layoutPicker.SelectedIndex;
        Check(layoutPicker.ItemCount==ControlLayout.Layouts.Length,"The Control layout picker does not list every layout.");
        Check(layoutPicker.IsEnabled&&layoutPicker.Items[0] is ComboBoxItem{IsEnabled:true}&&layoutPicker.Items[1] is ComboBoxItem{IsEnabled:false}&&
              layoutPicker.Items[2] is ComboBoxItem{IsEnabled:true},"The Fixed camera does not offer only Original and Hybrid.");
        layoutPicker.SelectedIndex=2;Dispatcher.UIThread.RunJobs();
        layoutPicker.SelectedIndex=1;Dispatcher.UIThread.RunJobs();
        Check(window.settings.ControlLayout=="hybrid"&&layoutPicker.SelectedIndex==2,"Modern can be chosen with the Fixed camera.");
        foreach(var (cameraIndex,index,name) in new[]{(0,0,"original"),(1,-1,"modern"),(0,2,"hybrid")}) {
            cameraMode.SelectedIndex=cameraIndex;Dispatcher.UIThread.RunJobs();
            if(index>=0){layoutPicker.SelectedIndex=index;Dispatcher.UIThread.RunJobs();}
            else Check(!layoutPicker.IsEnabled&&layoutPicker.SelectedIndex==1&&(Control<TextBlock>("ControlLayoutCameraNote").Text??"").Contains("Modern"),
                       "Third person does not select Modern without a choice.");
            string title=name=="hybrid"?"Hybrid":name=="modern"?"Modern":"Original";
            Check((Control<TextBlock>("ControlGuideTitle").Text??"").Contains(title),"The Button map guide does not follow the layout: "+name);
            Check(window.settings.ControlLayout==name,"The Control layout is not saved: "+name);
            Check(Control<StackPanel>("ControlGuideButtons").Children.Count==ControlLayout.Buttons(name).Count&&
                  Control<StackPanel>("ControlGuideSpecials").Children.Count==8,"The Button map guide is incomplete: "+name);
            Check((Control<TextBlock>("ControlLayoutHint").Text??"").StartsWith(title+":"),"The Control layout hint does not follow the layout: "+name);
            Check((Control<TextBlock>("KeyboardMovementNote").Text??"").Contains(name=="hybrid"?"on screen":"tank"),"The keyboard movement note does not follow the layout: "+name);
            var upBinding=window.GetVisualDescendants().OfType<Button>().FirstOrDefault(b=>b.Tag as string=="Up");
            var upTip=upBinding==null?"":ToolTip.GetTip(upBinding) as string??"";
            Check(upTip.Contains(name=="hybrid"?"on screen":"tank"),"The D-pad binding does not say what it does: "+name+" ("+upTip+")");
            if(name=="hybrid"){Control<Control>("ControlLayoutPicker").BringIntoView();Dispatcher.UIThread.RunJobs();
                using var top=window.CaptureRenderedFrame();top!.Save(Path.Combine(output,"Controller-hybrid.png"));}
            Control<Control>("ControlGuidePanel").BringIntoView();Dispatcher.UIThread.RunJobs();
            using var guide=window.CaptureRenderedFrame();guide!.Save(Path.Combine(output,"Controller-guide-"+name+".png"));
        }
        // Back on the Fixed camera its own choice returns.
        layoutPicker.SelectedIndex=0;Dispatcher.UIThread.RunJobs();
        cameraMode.SelectedIndex=2;Dispatcher.UIThread.RunJobs();
        Check(window.settings.ControlLayout=="modern","First person does not select Modern.");
        cameraMode.SelectedIndex=0;Dispatcher.UIThread.RunJobs();
        Check(window.settings.ControlLayout=="original"&&layoutPicker.SelectedIndex==0,"The Fixed camera does not bring back its layout.");
        layoutPicker.SelectedIndex=savedLayout;Dispatcher.UIThread.RunJobs();
        cameraMode.SelectedIndex=savedCamera;Dispatcher.UIThread.RunJobs();
        window.settings.FixedCameraLayout=savedFixed;
        // Game options (below Audio) owns "Start at the main menu"; switching it off keeps the intros.
        window.ShowPage("GameOptions");Dispatcher.UIThread.RunJobs();
        var skipIntro=Control<CheckBox>("SkipIntro");
        Check(skipIntro.IsVisible&&skipIntro.GetVisualAncestors().Contains(Control<Control>("PageGameOptions")),"Start at the main menu is not on Game options.");
        bool skipBefore=window.settings.SkipIntro;
        skipIntro.IsChecked=false;Dispatcher.UIThread.RunJobs();
        Check(!window.settings.SkipIntro&&IntroSkip.Environment("file1",window.settings.SkipIntro).Count==0,"Turning off Start at the main menu still skips the intros.");
        skipIntro.IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.SkipIntro&&IntroSkip.Environment("file1",window.settings.SkipIntro)["REO_SKIP_INTRO"]=="1","Start at the main menu does not skip the intros.");
        skipIntro.IsChecked=skipBefore;Dispatcher.UIThread.RunJobs();
        // Game options > Pause when the window loses focus: saved, and passed to single play only.
        var focusPause=Control<CheckBox>("PauseOnFocusLoss");
        bool focusBefore=window.settings.PauseOnFocusLoss;
        Check(focusPause.IsVisible&&focusPause.GetVisualAncestors().Contains(Control<Control>("PageGameOptions")),"Pause when the window loses focus is not on Game options.");
        focusPause.IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.PauseOnFocusLoss&&Settings.PausesOnFocusLoss(window.settings,false)&&!Settings.PausesOnFocusLoss(window.settings,true),"Pause when the window loses focus is not saved, or pauses online play.");
        focusPause.IsChecked=false;Dispatcher.UIThread.RunJobs();
        Check(!window.settings.PauseOnFocusLoss&&!Settings.PausesOnFocusLoss(window.settings,false),"Turning off Pause when the window loses focus still pauses.");
        focusPause.IsChecked=focusBefore;Dispatcher.UIThread.RunJobs();
        // Controller navigation (MainWindow.GamepadNavigation.cs): down moves to the next switch,
        // A toggles it, B goes back to Play, RB opens the next section.
        skipIntro.Focus(NavigationMethod.Directional);Dispatcher.UIThread.RunJobs();
        window.RunNavigation(window,NavigationCommand.Down);Dispatcher.UIThread.RunJobs();
        Check(ReferenceEquals(window.FocusManager?.GetFocusedElement(),focusPause),"Controller down from Start at the main menu did not reach Pause when the window loses focus: focus is on "+
              ((window.FocusManager?.GetFocusedElement() as Control)?.Name??window.FocusManager?.GetFocusedElement()?.GetType().Name??"nothing")+
              " (it started on "+((skipIntro.IsFocused?"SkipIntro":"something else"))+").");
        window.RunNavigation(window,NavigationCommand.Accept);Dispatcher.UIThread.RunJobs();
        Check(window.settings.PauseOnFocusLoss!=focusBefore,"Controller A did not toggle the focused switch.");
        window.RunNavigation(window,NavigationCommand.Accept);Dispatcher.UIThread.RunJobs();
        Check(window.settings.PauseOnFocusLoss==focusBefore,"Controller A did not toggle the switch back.");
        window.RunNavigation(window,NavigationCommand.Back);Dispatcher.UIThread.RunJobs();
        Check(Control<Control>("PagePlay").IsVisible&&!Control<Control>("PageGameOptions").IsVisible,"Controller B did not go back to Play.");
        window.RunNavigation(window,NavigationCommand.NextSection);Dispatcher.UIThread.RunJobs();
        Check(window.FocusManager?.GetFocusedElement() is Button{Tag:string section}&&section!="Play"&&Control<Control>("Page"+section).IsVisible,"Controller RB did not open the next section.");
        window.RunNavigation(window,NavigationCommand.PreviousSection);Dispatcher.UIThread.RunJobs();
        Check(Control<Control>("PagePlay").IsVisible,"Controller LB did not go back a section.");
        window.ShowPage("Coop");Control<RadioButton>("ModeHost").IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.ResolvedCoopMode=="host"&&Control<Control>("HostOptions").IsVisible&&!Control<Control>("JoinOptions").IsVisible,"Host mode did not reveal its RC1 controls.");
        using(var bitmap=window.CaptureRenderedFrame())bitmap!.Save(Path.Combine(output,"Coop-host.png"));
        Control<RadioButton>("ModeJoin").IsChecked=true;Dispatcher.UIThread.RunJobs();
        Check(window.settings.ResolvedCoopMode=="join"&&Control<Control>("JoinOptions").IsVisible&&!Control<Control>("HostOptions").IsVisible,"Join mode did not reveal its RC1 controls.");
        using(var bitmap=window.CaptureRenderedFrame())bitmap!.Save(Path.Combine(output,"Coop-join.png"));
        Control<RadioButton>("ModeOffline").IsChecked=true;
        // Patch notes: the sidebar button opens one scrolling window with the embedded notes.
        var notesButton=Control<Button>("PatchNotesButton");
        notesButton.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Dispatcher.UIThread.RunJobs();
        var notes=window.patchNotesWindow;
        Check(notes is {IsVisible:true}&&notes.Title=="Patch notes","Patch notes button did not open the patch notes window.");
        notesButton.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Dispatcher.UIThread.RunJobs();
        Check(window.patchNotesWindow==notes,"Patch notes opened a second window.");
        // The notes are this version's only (PATCH_NOTES.md is rewritten for each release): the
        // launcher's version heads them, and Older versions opens the Releases page.
        var notesScroll=notes!.GetVisualDescendants().OfType<ScrollViewer>().FirstOrDefault(s=>s.Name=="PatchNotesScroll");
        Check(notesScroll is {VerticalScrollBarVisibility:ScrollBarVisibility.Auto},"Patch notes are not shown in a scrolling view.");
        Check((notesScroll!.Content as StackPanel)?.Children.FirstOrDefault() is TextBlock{Text:var heading}&&heading=="v"+Updates.BuildLabel(window.root),"Patch notes are not headed by this launcher's version.");
        Check(notes.GetVisualDescendants().OfType<Button>().Any(b=>b.Name=="PatchNotesOlder"&&b.IsVisible),"Patch notes have no Older versions button.");
        // Release packages (Windows, Linux, the AppImage) and a checkout have PATCH_NOTES.md beside the
        // launcher: the window shows exactly that file, this release's notes and nothing older.
        string shippedNotes=Path.Combine(window.root,"PATCH_NOTES.md");
        if(File.Exists(shippedNotes))Check(PatchNotes.Load().Replace("\r\n","\n").Trim()==File.ReadAllText(shippedNotes).Replace("\r\n","\n").Trim(),"The launcher's patch notes are not the PATCH_NOTES.md shipped with it.");
        using(var bitmap=notes.CaptureRenderedFrame())bitmap!.Save(Path.Combine(output,"Patch-notes.png"));
        notes.Height=notes.MinHeight;Dispatcher.UIThread.RunJobs();
        if(notesScroll!.Extent.Height>notesScroll.Viewport.Height){
            notesScroll.Offset=new Vector(0,notesScroll.Extent.Height);Dispatcher.UIThread.RunJobs();
            Check(notesScroll.Offset.Y>0,"Patch notes do not scroll.");
        }
        notes.Close();Dispatcher.UIThread.RunJobs();
        Check(window.patchNotesWindow==null,"Closing the patch notes window did not release it.");
        // Setup guide: the sidebar's ? button opens one window with File #1 and File #2 steps,
        // naming the Play page's own buttons. It never opens by itself in a capture run.
        Check(window.setupGuideWindow==null&&!window.ShouldOpenSetupGuide(),"The setup guide opened by itself in a capture run.");
        var guideButton=Control<Button>("SetupGuideButton");
        Check(guideButton.IsVisible&&guideButton.Bounds.Width>0,"The setup guide's ? button is not shown.");
        guideButton.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Dispatcher.UIThread.RunJobs();
        var guideWindow=window.setupGuideWindow;
        Check(guideWindow is {IsVisible:true}&&guideWindow.Title==SetupGuide.Title,"The ? button did not open the setup guide.");
        guideButton.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));Dispatcher.UIThread.RunJobs();
        Check(window.setupGuideWindow==guideWindow,"The setup guide opened a second window.");
        var guideText=guideWindow!.GetVisualDescendants().OfType<TextBlock>().Select(t=>t.Text??"").ToList();
        foreach(string words in new[]{"Outbreak File #1","Outbreak File #2","SLUS-20765","SLUS-20984",
                                      "Click "+SetupGuide.ChooseIso,"Click "+SetupGuide.Build,"Click "+SetupGuide.Play("File #1")})
            Check(guideText.Any(t=>t.Contains(words)),"The setup guide does not say: "+words);
        Check(window.SetupGuideLabelsMatch(),"The setup guide names buttons the Play page does not show.");
        using(var bitmap=guideWindow.CaptureRenderedFrame())bitmap!.Save(Path.Combine(output,"Setup-guide.png"));
        guideWindow.Close();Dispatcher.UIThread.RunJobs();
        Check(window.setupGuideWindow==null,"Closing the setup guide did not release it.");
        window.ShowPage("Setup");var developer=Control<Expander>("DeveloperFiles");
        Check(developer.IsVisible==!AppLayout.Packaged(window.root),"Developer setup visibility does not match the installation type.");
        if(developer.IsVisible) {
            developer.IsExpanded=true;Dispatcher.UIThread.RunJobs();
            Check(developer.GetVisualDescendants().OfType<Border>().Any(b=>b.Name=="OptionsBody"&&b.IsVisible&&b.Bounds.Height>0),"RC1 expandable section did not open.");developer.IsExpanded=false;
        }
        window.CheckGraphicsPreviewReentry(Check);
        window.CheckHostingSummary(Check);
        window.CheckActivityOverlay(Check, output);
        bool mediaChecked=false;
        string? ffmpeg=null;try{ffmpeg=PlatformServices.Ffmpeg();}catch(IOException){}
        Check(!args.Contains("--require-media") || ffmpeg!=null,"This regression run requires a real FFmpeg decoder; video checks must not be skipped.");
        if(ffmpeg!=null) {
            string clip=Path.Combine(Path.GetFullPath(output),"decoder-fixture.avi");
            var start=new ProcessStartInfo(ffmpeg){UseShellExecute=false,RedirectStandardError=true};
            foreach(string argument in new[]{"-hide_banner","-loglevel","error","-y","-f","lavfi","-i","testsrc2=size=64x64:rate=10","-t","1","-c:v","mpeg4",clip})start.ArgumentList.Add(argument);
            using(var child=Process.Start(start)!) {string error=child.StandardError.ReadToEnd();Check(child.WaitForExit(15000)&&child.ExitCode==0,"Bundled FFmpeg fixture failed: "+error);}
            using var surface=new VideoSurface();int frames=0;bool opened=false;surface.MediaOpened+=(_,_)=>opened=true;surface.Open(clip);surface.Play();
            var timer=Stopwatch.StartNew();while(!opened&&timer.Elapsed.TotalSeconds<15){Dispatcher.UIThread.RunJobs();Thread.Sleep(10);}frames=opened?3:0;
            Check(frames>=3&&surface.HasVideo,"Background-video worker did not decode frames.");
            Check(surface.NaturalDuration is {} length&&Math.Abs(length.TotalSeconds-1)<.2,"Background video duration was not read.");
            surface.Pause();double held=surface.Position.TotalSeconds;var pause=Stopwatch.StartNew();while(pause.Elapsed.TotalSeconds<.4){Dispatcher.UIThread.RunJobs();Thread.Sleep(10);}
            Check(surface.Position.TotalSeconds==held,"Paused background video kept advancing.");
            bool ended=false;surface.MediaEnded+=(_,_)=>ended=true;surface.Play();timer.Restart();while(!ended&&timer.Elapsed.TotalSeconds<10){Dispatcher.UIThread.RunJobs();Thread.Sleep(10);}
            Check(ended&&surface.Position.TotalSeconds>.8,"Background video did not reach its end.");
            Check(surface.DecodeCompletion.IsCompleted&&!surface.HasDecoder,"Completed video retained a disposed decoder handle.");
            surface.Close();Check(!surface.HasVideo,"Stopped video retained its frame.");
            // Exercise teardown while the worker is starting, rendering, seeking,
            // and exiting. Wait for every run so faults cannot hide in discarded tasks.
            var decoding=new List<Task>();
            for(int i=0;i<30;i++) {
                surface.Open(clip);surface.Play();decoding.Add(surface.DecodeCompletion);
                if(i%3==0) {
                    var until=Stopwatch.StartNew();
                    while(!surface.HasVideo&&until.Elapsed.TotalSeconds<3){Dispatcher.UIThread.RunJobs();Thread.Sleep(2);}
                    surface.Position=TimeSpan.FromSeconds(.8);decoding.Add(surface.DecodeCompletion);
                }
                surface.Close();Dispatcher.UIThread.RunJobs();
            }
            timer.Restart();while(decoding.Any(t=>!t.IsCompleted)&&timer.Elapsed.TotalSeconds<10){Dispatcher.UIThread.RunJobs();Thread.Sleep(2);}
            Check(decoding.All(t=>t.IsCompletedSuccessfully)&&!surface.HasDecoder,"Cancelled/seeking video left a decoder running or faulted during close.");
            window.CheckBackgroundVideoNavigation(clip,Check);
            mediaChecked=true;
        }
        File.WriteAllText(Path.Combine(output,"visual-brushes.txt"),string.Join("\n",window.GetVisualDescendants().OfType<Avalonia.Controls.Control>().Select(c=>$"{c.GetType().Name} {c.Name} {c.Bounds} bg={c.GetValue(TemplatedControl.BackgroundProperty)}")));
        if(OperatingSystem.IsWindows()&&Environment.GetEnvironmentVariable("GITHUB_ACTIONS")=="true")
            Console.WriteLine("::notice title=GDI metrics Segoe UI (size:height/ascent/descent)::"+Compatibility.GdiText.Metrics("Segoe UI"));
        // --play from a shortcut (#132): refusals never start a game and leave the window up with the reason.
        string selectedGame=window.settings.SelectedGame;
        var play=window.PlayFromCommandLine("file3");
        while(!play.IsCompleted){Dispatcher.UIThread.RunJobs();Thread.Sleep(1);}
        Check(play.IsCompletedSuccessfully&&window.Status.Text!.Contains("unknown game")&&window.settings.SelectedGame==selectedGame&&
              window.WindowState!=WindowState.Minimized&&!window.game.Running,"--play accepted an unknown game.");
        play=window.PlayFromCommandLine("file2");
        while(!play.IsCompleted){Dispatcher.UIThread.RunJobs();Thread.Sleep(1);}
        // File #2 is not offered until the 2.0 changes are ported to it (GameDefinition.FileTwoReady),
        // and source packages build File #1 only so far (MainWindow.Playable).
        Check(play.IsCompletedSuccessfully&&window.Status.Text!.StartsWith(!GameDefinition.FileTwoReady||SourceGameBuild.IsPackage(window.root)
                  ? "Outbreak: File #2 is not available" : "Set up Outbreak: File #2")&&
              window.WindowState!=WindowState.Minimized&&!window.game.Running,"--play without game files did not explain the missing setup: "+window.Status.Text);
        // Linux checkouts compile File #1 from the player's ISO (tools/linux/build.py), so a missing
        // game build means "choose your ISO, then Build game", never "No game build found".
        string root=PlatformPaths.FindRoot(AppContext.BaseDirectory);
        if(SourceGameBuild.Available(root,"file1")) {
            window.settings.SelectedGame="file1";
            window.settings.Exe=Path.Combine(Path.GetFullPath(output),"not-built","reo_recomp");
            window.settings.Iso="";
            window.ShowPage("Play");window.RefreshGameUi();Dispatcher.UIThread.RunJobs();
            Check(Control<TextBlock>("NextStepTitle").Text!="No game build found",
                  "Linux checkout without a game build must offer the ISO build, not 'No game build found'.");
            // Opt-in end to end: choose a real disc, see Build game, press it and wait for the game.
            if(Environment.GetEnvironmentVariable("REO_CHECK_ISO_FILE1") is {Length:>0} iso&&File.Exists(iso)) {
                window.settings.Iso=iso;window.RefreshGameUi();
                var button=Control<Button>("NextStepButton");
                var wait=Stopwatch.StartNew();
                while(wait.Elapsed.TotalSeconds<120&&button.Content as string!="Build game"){Dispatcher.UIThread.RunJobs();Thread.Sleep(50);window.RefreshGameUi();}
                Check(button.IsVisible&&button.Content as string=="Build game"&&Control<TextBlock>("NextStepTitle").Text=="Build the game",
                      "Choosing a valid ISO did not offer Build game: "+Control<TextBlock>("NextStepTitle").Text);
                Console.WriteLine("[linux-build-check] Build game offered; building...");
                button.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                wait.Restart();
                while(wait.Elapsed.TotalMinutes<60&&(window.Launching||!File.Exists(window.settings.GetExe()))&&!window.Status.Text!.StartsWith("Could not")){Dispatcher.UIThread.RunJobs();Thread.Sleep(50);}
                window.RefreshGameUi();Dispatcher.UIThread.RunJobs();
                Check(File.Exists(window.settings.GetExe())&&!window.Launching,"The Build game button did not produce a game: "+window.Status.Text);
                Check(!Control<Border>("NextStep").IsVisible||Control<TextBlock>("NextStepTitle").Text!="Build the game",
                      "After building, the Play tab still asks to build: "+Control<TextBlock>("NextStepTitle").Text);
                Console.WriteLine("[linux-build-check] built "+window.settings.GetExe()+" — "+window.Status.Text);
                // A built game can be compiled again from Setup (after an update or a bad build).
                var rebuild=Control<Button>("RebuildGameButton");
                Check(rebuild.IsVisible&&rebuild.IsEnabled,"Rebuild game is not offered once the Linux game is built.");
                if(Environment.GetEnvironmentVariable("REO_CHECK_REBUILD")=="1") {
                    Console.WriteLine("[linux-build-check] Rebuild game pressed; rebuilding...");
                    rebuild.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                    wait.Restart();
                    while(wait.Elapsed.TotalSeconds<2&&!window.Launching){Dispatcher.UIThread.RunJobs();Thread.Sleep(20);}
                    while(wait.Elapsed.TotalMinutes<60&&window.Launching){Dispatcher.UIThread.RunJobs();Thread.Sleep(50);}
                    Check(window.Status.Text=="Game rebuilt. Ready to play."&&File.Exists(window.settings.GetExe()),
                          "Rebuild game did not finish: "+window.Status.Text);
                    Console.WriteLine("[linux-build-check] "+window.Status.Text);
                }
            }
        }
        window.Close();
        File.WriteAllText(Path.Combine(output,"report.json"),JsonSerializer.Serialize(new{passed=true,pages=14,checks,mediaChecked}));
        return 0;
    }
}

public partial class MainWindow {
    internal void CheckBackgroundVideoNavigation(string clip,Action<bool,string> check) {
        // The normal refresh suppresses movies for static captures. Pause only
        // that refresh while this check explicitly supplies an asset-free clip.
        bool ticking=timer.IsEnabled, available=NavDeveloper.IsEnabled;
        timer.Stop();NavDeveloper.IsEnabled=true;
        try {
            for(int i=0;i<6;i++) {
                ShowPage("Play");
                backgroundPlayer!.SetPlaylist("navigation-fixture",[clip]);
                backgroundPlayer.Suspend(false);
                var wait=Stopwatch.StartNew();
                while(!backgroundPlayer.HasVideo&&wait.Elapsed.TotalSeconds<4){Dispatcher.UIThread.RunJobs();Thread.Sleep(2);}
                check(backgroundPlayer.HasVideo,"Synthetic background movie did not start before navigating to Developer: "+backgroundPlayer.LastError);
                // Follow the routed click -> ShowPage -> Suspend -> Close path
                // reported by Windows' unhandled-exception event.
                NavDeveloper.RaiseEvent(new RoutedEventArgs(Button.ClickEvent));
                Dispatcher.UIThread.RunJobs();
                check(currentPage=="Developer"&&!backgroundPlayer.HasVideo,"Developer navigation failed to release active background video.");
            }
        } finally {
            backgroundPlayer!.Suspend(true);
            backgroundPlayer.SetPlaylist(settings.Game.Id,[]);
            NavDeveloper.IsEnabled=available;
            if(ticking)timer.Start();
        }
    }
    internal void CheckHostingSummary(Action<bool, string> check) {
        var previousMode = settings.CoopMode;
        string previousHost = settings.CoopHost, previousUsername = settings.AccountUsername;
        try {
            settings.CoopMode = "host";
            settings.CoopHost = "192.0.2.1";
            settings.AccountUsername = "hosttest";
            serverStarting = false;
            RefreshOnlineUi();
            check(PlayNetworkSummary.Text == "Hosting not running (see Co-op)", "Stopped hosting is presented as still opening.");
            check(StartServerButton.IsVisible, "Stopped hosting has no start/retry button after reopening the launcher.");
            serverStarting = true;
            RefreshOnlineUi();
            check(PlayNetworkSummary.Text == "Hosting (opening your game...)", "Active hosting startup is not shown.");
            check(!StartServerButton.IsVisible, "Hosting offers another startup while setup is in progress.");
        } finally {
            serverStarting = false;
            settings.CoopMode = previousMode;
            settings.CoopHost = previousHost;
            settings.AccountUsername = previousUsername;
            RefreshOnlineUi();
        }
    }

    // Exercise the actual layout callback which can synchronously request another preview frame.
    internal void CheckGraphicsPreviewReentry(Action<bool, string> check) {
        ShowPage("Graphics"); Dispatcher.UIThread.RunJobs();
        graphicsPreviewLoad?.Cancel();
        // Showing the page may already have a frame in flight; let it finish so this check owns the next one.
        for (var idle = Stopwatch.StartNew(); graphicsPreviewBusy && idle.Elapsed.TotalSeconds < 20;) {
            Dispatcher.UIThread.RunJobs(); Thread.Sleep(1);
        }
        graphicsScene = null;
        // A collapsed control keeps its last arranged size on some platforms (macOS), so showing it
        // again need not raise SizeChanged. Give it a different size so the render's own layout pass
        // always reaches the callback, as a first show does.
        double previousWidth = GraphicsGpuView.Width;
        GraphicsGpuView.Width = Math.Max(32, GraphicsGpuView.Bounds.Width - 7);
        GraphicsGpuView.Visibility = Visibility.Collapsed;
        UpdateLayout();
        var positions = new[] { System.Numerics.Vector3.Zero, System.Numerics.Vector3.UnitY };
        var skin = new GamePreviewScene.Skin(positions, positions.ToArray(), positions.ToArray(), positions.ToArray(), [[], []]);
        graphicsScene = new([], [], [], [skin], "synthetic layout regression");
        graphicsPreviewFaulted = false;
        graphicsPreviewVersion++;
        graphicsPreviewNextFrame = 0;
        graphicsPreviewTimer.Stop();
        bool reentered = false, ownedDuringLayout = false, nestedCompleted = false;
        void Reenter(object? sender, SizeChangedEventArgs args) {
            if (reentered) return;
            reentered = true;
            ownedDuringLayout = graphicsPreviewBusy;
            nestedCompleted = RenderGraphicsPreview().IsCompleted;
        }
        GraphicsGpuView.SizeChanged += Reenter;
        string guard = $"active={GraphicsPreviewActive} busy={graphicsPreviewBusy} faulted={graphicsPreviewFaulted} stage={GraphicsPreviewStage.ActualWidth}x{GraphicsPreviewStage.ActualHeight} pageVisible={PageGraphics.IsEffectivelyVisible} launching={launching}";
        try {
            var render = RenderGraphicsPreview();
            var deadline = Stopwatch.StartNew();
            while (!render.IsCompleted && deadline.Elapsed.TotalSeconds < 20) {
                Dispatcher.UIThread.RunJobs(); Thread.Sleep(1);
            }
            check(render.IsCompletedSuccessfully, "Preview did not complete after a layout reentry.");
            check(reentered && ownedDuringLayout && nestedCompleted,
                $"Layout preview ownership: callback={reentered}, busy={ownedDuringLayout}, nestedCompleted={nestedCompleted}. {guard}");
        } finally {
            GraphicsGpuView.SizeChanged -= Reenter;
            GraphicsGpuView.Width = previousWidth;
            ShowPage("Play");
            graphicsScene = null;
            graphicsPreviewSource = "";
            graphicsPreviewVersion++;
        }
    }
}
