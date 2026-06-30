using BareEngine.API;

public class HelloScript : Behaviour
{
    protected override void Awake() => System.Console.WriteLine("Hello from script");
}

public static class HelloScriptBootstrap
{
    public static int Run(IntPtr arg, int argLength)
    {
        var script = new HelloScript();
        script.InvokeAwake();
        return 0;
    }
}

public static class Program
{
    public static int Main() => HelloScriptBootstrap.Run(IntPtr.Zero, 0);
}