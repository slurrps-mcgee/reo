namespace Outbreak.Launcher;

public enum NavigationCommand { Up, Down, Left, Right, Accept, Back, PreviousSection, NextSection }
public readonly record struct NavRect(double X, double Y, double Width, double Height) {
    public double Right => X + Width;
    public double Bottom => Y + Height;
}

// Launcher controller navigation (desktop MainWindow.GamepadNavigation.cs, Steam Deck and TV):
// turns the controllers' buttons into focus commands. The D-pad, or the left stick pushed past
// half way, moves; a held direction moves again after 400 ms, then every 110 ms. A accepts, B goes
// back, LB and RB change section. After Reset (navigation starts, or the launcher comes back to
// the front), buttons that are already held do nothing until they are released.
public sealed class GamepadNavigator {
    public const ushort Up = 0x1, Down = 0x2, Left = 0x4, Right = 0x8, LB = 0x100, RB = 0x200, A = 0x1000, B = 0x2000;
    const ushort Directions = Up | Down | Left | Right;
    const int StickThreshold = 16384;
    public const long FirstRepeatMs = 400, RepeatMs = 110;
    ushort previous = 0xffff;
    ushort held;
    long nextRepeat;

    public void Reset() { previous = 0xffff; held = 0; }

    public IReadOnlyList<NavigationCommand> Step(Pad pad, long nowMs) {
        ushort buttons = pad.Buttons;
        // The stick counts as the D-pad along its stronger axis (Y is up).
        if (Math.Abs((int)pad.LY) >= Math.Abs((int)pad.LX)) {
            if (pad.LY > StickThreshold) buttons |= Up;
            else if (pad.LY < -StickThreshold) buttons |= Down;
        } else {
            if (pad.LX < -StickThreshold) buttons |= Left;
            else if (pad.LX > StickThreshold) buttons |= Right;
        }
        var commands = new List<NavigationCommand>();
        ushort pressed = (ushort)(buttons & ~previous);
        previous = buttons;
        ushort newDirection = (ushort)(pressed & Directions);
        if (newDirection != 0) {
            held = (ushort)(newDirection & -newDirection);  // one direction: the lowest new bit
            nextRepeat = nowMs + FirstRepeatMs;
            commands.Add(Command(held));
        } else if (held != 0 && (buttons & held) != 0) {
            if (nowMs >= nextRepeat) {
                nextRepeat = nowMs + RepeatMs;
                commands.Add(Command(held));
            }
        } else held = 0;
        if ((pressed & A) != 0) commands.Add(NavigationCommand.Accept);
        if ((pressed & B) != 0) commands.Add(NavigationCommand.Back);
        if ((pressed & LB) != 0) commands.Add(NavigationCommand.PreviousSection);
        if ((pressed & RB) != 0) commands.Add(NavigationCommand.NextSection);
        return commands;
    }

    // The control to move to: the nearest one lying beyond the focused one in that direction
    // (overlaps of up to a quarter of the smaller size count, for rows that touch). Distance is
    // the gap along the direction plus three times the sideways gap, so a control in line wins
    // over a closer one off to the side. -1 when there is none.
    public static int Nearest(NavRect from, IReadOnlyList<NavRect> candidates, NavigationCommand direction) {
        int best = -1;
        double bestScore = double.MaxValue;
        for (int i = 0; i < candidates.Count; ++i) {
            var c = candidates[i];
            double slackY = Math.Min(from.Height, c.Height) / 4, slackX = Math.Min(from.Width, c.Width) / 4;
            double along = direction switch {
                NavigationCommand.Down => c.Y >= from.Bottom - slackY ? Math.Max(0, c.Y - from.Bottom) : double.NaN,
                NavigationCommand.Up => c.Bottom <= from.Y + slackY ? Math.Max(0, from.Y - c.Bottom) : double.NaN,
                NavigationCommand.Right => c.X >= from.Right - slackX ? Math.Max(0, c.X - from.Right) : double.NaN,
                NavigationCommand.Left => c.Right <= from.X + slackX ? Math.Max(0, from.X - c.Right) : double.NaN,
                _ => double.NaN
            };
            if (double.IsNaN(along)) continue;
            bool vertical = direction is NavigationCommand.Up or NavigationCommand.Down;
            double sideways = vertical ? Math.Max(0, Math.Max(c.X - from.Right, from.X - c.Right))
                                       : Math.Max(0, Math.Max(c.Y - from.Bottom, from.Y - c.Bottom));
            double score = along + 3 * sideways;
            if (score < bestScore) { bestScore = score; best = i; }
        }
        return best;
    }

    static NavigationCommand Command(ushort direction) => direction switch {
        Up => NavigationCommand.Up,
        Down => NavigationCommand.Down,
        Left => NavigationCommand.Left,
        _ => NavigationCommand.Right
    };
}
