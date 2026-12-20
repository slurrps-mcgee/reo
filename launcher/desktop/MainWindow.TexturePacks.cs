namespace Outbreak.Launcher.Desktop;

// Texture packs page: lists the HD texture packs installed for the selected game, turns them on and
// off, orders them and imports new ones (TexturePacks.cs). Graphics previews the chosen pack on Kevin.
public partial class MainWindow {
    IReadOnlyList<TexturePack> installedTexturePacks = Array.Empty<TexturePack>();
    bool refreshingTexturePacks, importingTexturePack;

    void ReloadTexturePacks(object? sender, RoutedEventArgs e) => RefreshTexturePacks();

    void RefreshTexturePacks() {
        string game = settings.Game.Id;
        TexturePackGame.Text = game == "file1" ? "OUTBREAK / FILE #1" : "OUTBREAK / FILE #2";
        refreshingTexturePacks = true;
        EnableTexturePacks.IsChecked = settings.TexturePacksEnabled;
        refreshingTexturePacks = false;
        TexturePackList.Children.Clear();
        try {
            installedTexturePacks = TexturePacks.Installed(root);
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException) {
            installedTexturePacks = Array.Empty<TexturePack>();
            Status.Text = error.Message;
        }
        string serial = TexturePacks.Serial(game);
        var enabled = TexturePacks.Enabled(settings, game, installedTexturePacks);
        // Enabled packs first in priority order, then the rest alphabetically.
        var forGame = enabled.Concat(TexturePacks.ForGame(installedTexturePacks, game)
            .Where(p => !enabled.Any(e => e.Name.Equals(p.Name, StringComparison.OrdinalIgnoreCase)))).ToList();
        if (forGame.Count == 0)
            TexturePackList.Children.Add(new Rc1TextBlock {
                Text = $"No texture packs for this game yet. Import a PCSX2 texture pack (.zip) made for {serial}.",
                TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 18, 0, 0) });
        int number = 0;
        foreach (var pack in forGame) {
            int priority = enabled.FindIndex(p => p.Name.Equals(pack.Name, StringComparison.OrdinalIgnoreCase));
            var row = new Grid { Margin = new Thickness(0, 0, 0, 4) };
            row.ColumnDefinitions.Add(new ColumnDefinition());
            row.ColumnDefinitions.Add(new ColumnDefinition { Width = GridLength.Auto });
            var content = new Grid();
            content.ColumnDefinitions.Add(new ColumnDefinition { Width = new GridLength(34) });
            content.ColumnDefinitions.Add(new ColumnDefinition());
            content.Children.Add(new Rc1TextBlock { Text = (++number).ToString("00"), FontSize = 14,
                Foreground = VisualPalette.Brush(Palette.TextMuted), VerticalAlignment = VerticalAlignment.Center });
            var text = new StackPanel { VerticalAlignment = VerticalAlignment.Center };
            Grid.SetColumn(text, 1);
            content.Children.Add(text);
            text.Children.Add(new Rc1TextBlock { Text = pack.DisplayName, FontSize = 18, TextWrapping = TextWrapping.Wrap });
            string detail = pack.Error.Length > 0 ? pack.Error
                : $"{pack.TexturesFor(serial):N0} textures · {TexturePacks.SizeText(pack.Size)} · " +
                  (pack.IsArchive ? "zip" : "folder") + (pack.Removable ? "" : " · beside the launcher") +
                  (priority == 0 && enabled.Count > 1 ? " · highest priority" : "");
            text.Children.Add(new Rc1TextBlock { Text = detail, Style = (Style)FindResource("Hint"), FontSize = 14,
                LineHeight = 20, TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 3, 0, 0) });
            var toggle = new CheckBox { Content = content, IsEnabled = pack.Supports(serial), IsChecked = priority >= 0,
                Tag = pack, Style = (Style)FindResource("CheatOption") };
            Avalonia.Automation.AutomationProperties.SetName(toggle, pack.DisplayName);
            Avalonia.Automation.AutomationProperties.SetHelpText(toggle, detail);
            toggle.IsCheckedChanged += TexturePackChosen;
            row.Children.Add(toggle);
            var actions = new StackPanel { Orientation = Orientation.Horizontal, VerticalAlignment = VerticalAlignment.Center,
                Margin = new Thickness(8, 0, 0, 0) };
            Grid.SetColumn(actions, 1);
            Button Action(string label, string name, bool available, Action run) {
                var button = new Button { Content = label, Padding = new Thickness(10, 4), Margin = new Thickness(4, 0, 0, 0),
                    FontSize = 14, IsEnabled = available };
                Avalonia.Automation.AutomationProperties.SetName(button, name + " " + pack.DisplayName);
                button.Click += (_, _) => run();
                return button;
            }
            if (enabled.Count > 1 && priority >= 0) {
                actions.Children.Add(Action("↑", "Raise priority of", priority > 0, () => MoveTexturePack(pack, -1)));
                actions.Children.Add(Action("↓", "Lower priority of", priority < enabled.Count - 1, () => MoveTexturePack(pack, 1)));
            }
            if (pack.Removable)
                actions.Children.Add(Action("Remove", "Remove", true, () => RemoveTexturePack(pack)));
            row.Children.Add(actions);
            TexturePackList.Children.Add(row);
        }
        // Packs for the other game, so a pack that does not show up is explained.
        var other = installedTexturePacks.Where(p => p.Error.Length == 0 && !p.Supports(serial)).ToList();
        if (other.Count > 0)
            TexturePackList.Children.Add(new Rc1TextBlock {
                Text = "For the other game: " + string.Join(", ", other.Select(p => p.DisplayName)),
                Style = (Style)FindResource("Hint"), FontSize = 14, TextWrapping = TextWrapping.Wrap,
                Margin = new Thickness(0, 10, 0, 0) });
        UpdateTexturePackState();
        RefreshPreviewTexturePacks();
    }

    void UpdateTexturePackState() {
        bool locked = game.Running || launching;
        TexturePackControls.IsEnabled = !locked;
        TexturePackActions.IsEnabled = !locked && !importingTexturePack;
        TexturePackSessionNote.Visibility = locked ? Visibility.Visible : Visibility.Collapsed;
        TexturePackSessionNote.Text = "Stop the game to change texture packs. Your selections are preserved.";
        int count = TexturePacks.Enabled(settings, settings.Game.Id, installedTexturePacks).Count;
        TexturePackSelectionState.Text = !settings.TexturePacksEnabled ? "Original textures"
            : count == 1 ? "1 pack enabled" : $"{count} packs enabled";
    }

    void SaveTexturePackSettings() {
        try {
            settings.Save();
        } catch (IOException error) {
            Status.Text = error.Message;
        }
    }

    void TexturePackToggled(object? sender, RoutedEventArgs e) {
        if (!initialized || refreshingTexturePacks || game.Running || launching) return;
        settings.TexturePacksEnabled = EnableTexturePacks.IsChecked == true;
        SaveTexturePackSettings();
        UpdateTexturePackState();
        RefreshPreviewTexturePacks();
    }

    void TexturePackChosen(object? sender, RoutedEventArgs e) {
        if (!initialized || refreshingTexturePacks || game.Running || launching || sender is not CheckBox { Tag: TexturePack pack } box) return;
        TexturePacks.SetEnabled(settings, settings.Game.Id, pack, box.IsChecked == true, installedTexturePacks);
        SaveTexturePackSettings();
        RefreshTexturePacks();
    }

    void MoveTexturePack(TexturePack pack, int direction) {
        if (game.Running || launching) return;
        TexturePacks.Move(settings, settings.Game.Id, pack, direction, installedTexturePacks);
        SaveTexturePackSettings();
        RefreshTexturePacks();
    }

    async void RemoveTexturePack(TexturePack pack) {
        if (game.Running || launching) return;
        var answer = await MessageBox.Show(this,
            $"Move the texture pack “{pack.DisplayName}” to the {PlatformText.RecycleBin}? It is removed for both games.",
            "Remove texture pack", MessageBoxButton.YesNo, MessageBoxImage.Warning, MessageBoxResult.No);
        if (answer != MessageBoxResult.Yes) return;
        try {
            TexturePacks.Remove(settings, pack);
            SaveTexturePackSettings();
            previewPackCache.Remove(pack.Path);
            Status.Text = $"Moved {pack.DisplayName} to the {PlatformText.RecycleBin}.";
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException or OperationCanceledException) {
            Status.Text = "The texture pack could not be removed: " + error.Message;
        }
        RefreshTexturePacks();
    }

    async void ImportTexturePack(object? sender, RoutedEventArgs e) {
        var dialog = new OpenFileDialog { Title = "Import texture pack", Filter = "Texture packs (*.zip)|*.zip", CheckFileExists = true };
        if (await dialog.ShowDialog(this) != true) return;
        await RunTexturePackImport(dialog.FileName);
    }

    async void ImportTexturePackFolder(object? sender, RoutedEventArgs e) {
        var dialog = new OpenFolderDialog { Title = "Import texture pack folder" };
        if (await dialog.ShowDialog(this) != true) return;
        await RunTexturePackImport(dialog.FolderName);
    }

    async Task RunTexturePackImport(string source) {
        if (importingTexturePack || game.Running || launching) return;
        importingTexturePack = true;
        using var cancel = new CancellationTokenSource();
        TexturePackProgress.Value = 0;
        TexturePackProgress.Visibility = Visibility.Visible;
        UpdateTexturePackState();
        Status.Text = "Importing texture pack…";
        try {
            var progress = new Progress<double>(value => TexturePackProgress.Value = Math.Clamp(value * 100, 0, 100));
            var pack = await Task.Run(() => TexturePacks.Import(source, progress, cancel.Token));
            // A pack imported here is wanted: put it at the top for each game it covers.
            installedTexturePacks = TexturePacks.Installed(root);
            foreach (string id in new[] { "file1", "file2" })
                if (pack.Supports(TexturePacks.Serial(id)) && settings.EnabledTexturePacks?.ContainsKey(id) == true)
                    TexturePacks.SetEnabled(settings, id, pack, true, installedTexturePacks);
            SaveTexturePackSettings();
            Status.Text = pack.Supports(TexturePacks.Serial(settings.Game.Id))
                ? $"Imported {pack.DisplayName}. It applies on the next launch."
                : $"Imported {pack.DisplayName}. It is made for the other game.";
        } catch (OperationCanceledException) {
            Status.Text = "Texture pack import cancelled.";
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException or InvalidDataException) {
            Status.Text = "The texture pack could not be imported: " + error.Message;
        } finally {
            importingTexturePack = false;
            TexturePackProgress.Visibility = Visibility.Collapsed;
            RefreshTexturePacks();
        }
    }

    void OpenTexturePackFolder(object? sender, RoutedEventArgs e) {
        try {
            Directory.CreateDirectory(TexturePacks.Folder);
            Process.Start(new ProcessStartInfo(TexturePacks.Folder) { UseShellExecute = true });
        } catch (Exception error) when (error is IOException or UnauthorizedAccessException or System.ComponentModel.Win32Exception) {
            Status.Text = error.Message;
        }
    }
}
