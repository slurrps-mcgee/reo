using Outbreak.Launcher;

// Launcher controller navigation: buttons and the left stick become focus commands.
static class GamepadNavigatorTests {
    internal static void Run(Action<bool, string> check) {
        var nav = new GamepadNavigator();
        IReadOnlyList<NavigationCommand> Step(Pad pad, long ms) => nav.Step(pad, ms);
        var idle = new Pad();

        check(Step(new Pad(GamepadNavigator.A), 0).Count == 0, "a button held when navigation starts does nothing");
        check(Step(new Pad(GamepadNavigator.A), 16).Count == 0, "and keeps doing nothing while it stays held");
        Step(idle, 32);
        check(Step(new Pad(GamepadNavigator.A), 48).SequenceEqual(new[] { NavigationCommand.Accept }), "A accepts once released and pressed again");
        check(Step(new Pad(GamepadNavigator.A), 64).Count == 0, "a held A accepts only once");
        Step(idle, 80);
        check(Step(new Pad(GamepadNavigator.B), 96).SequenceEqual(new[] { NavigationCommand.Back }), "B goes back");
        check(Step(new Pad(GamepadNavigator.LB | GamepadNavigator.RB), 112)
                  .SequenceEqual(new[] { NavigationCommand.PreviousSection, NavigationCommand.NextSection }),
              "LB and RB change section");
        Step(idle, 128);

        check(Step(new Pad(GamepadNavigator.Down), 1000).SequenceEqual(new[] { NavigationCommand.Down }), "the D-pad moves");
        check(Step(new Pad(GamepadNavigator.Down), 1000 + GamepadNavigator.FirstRepeatMs - 1).Count == 0, "a held direction waits before repeating");
        check(Step(new Pad(GamepadNavigator.Down), 1000 + GamepadNavigator.FirstRepeatMs).SequenceEqual(new[] { NavigationCommand.Down }),
              "then moves again");
        check(Step(new Pad(GamepadNavigator.Down), 1000 + GamepadNavigator.FirstRepeatMs + GamepadNavigator.RepeatMs - 1).Count == 0 &&
              Step(new Pad(GamepadNavigator.Down), 1000 + GamepadNavigator.FirstRepeatMs + GamepadNavigator.RepeatMs).Count == 1,
              "and keeps repeating at the faster rate");
        Step(idle, 2000);
        check(Step(new Pad(LY: 30000), 2016).SequenceEqual(new[] { NavigationCommand.Up }), "the left stick up moves up");
        Step(idle, 2032);
        check(Step(new Pad(LX: -30000, LY: 20000), 2048).SequenceEqual(new[] { NavigationCommand.Left }),
              "a diagonal stick moves along its stronger axis only");
        Step(idle, 2064);
        check(Step(new Pad(LX: 12000), 2080).Count == 0, "a stick pushed less than half way does nothing");

        // Moving focus: a sidebar on the left, a column of switches on the right.
        var sidebar = new NavRect(0, 0, 200, 40);
        var rects = new List<NavRect> {
            sidebar,                               // 0
            new(0, 50, 200, 40),                   // 1 the next sidebar button
            new(800, 0, 60, 30),                   // 2 a switch
            new(800, 120, 60, 30),                 // 3 the switch below it
            new(300, 60, 400, 30),                 // 4 a wide slider between them, off to the left
            new(800, 400, 60, 30)                  // 5 far below
        };
        check(GamepadNavigator.Nearest(rects[2], rects, NavigationCommand.Down) == 3,
              "down moves to the control in line below, not a nearer one off to the side");
        check(GamepadNavigator.Nearest(rects[3], rects, NavigationCommand.Up) == 2, "up moves back");
        check(GamepadNavigator.Nearest(sidebar, rects, NavigationCommand.Down) == 1, "down in the sidebar moves to the next section");
        check(GamepadNavigator.Nearest(rects[2], rects, NavigationCommand.Left) is 4 or 0, "left leaves the switch for something on its left");
        check(GamepadNavigator.Nearest(sidebar, rects, NavigationCommand.Right) is 2 or 4, "right leaves the sidebar for the page");
        check(GamepadNavigator.Nearest(rects[5], rects, NavigationCommand.Down) == -1, "nothing below the last control: focus stays");
        check(GamepadNavigator.Nearest(sidebar, rects, NavigationCommand.Up) == -1, "nothing above the first sidebar button");

        Step(new Pad(GamepadNavigator.Right), 3000);
        nav.Reset();
        check(Step(new Pad(GamepadNavigator.Right), 3016).Count == 0 && Step(new Pad(GamepadNavigator.Right), 5000).Count == 0,
              "after Reset a held direction neither moves nor repeats");
    }
}
