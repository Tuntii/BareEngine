using System.Runtime.InteropServices;
using BareEngine.API;

public class MoveScript : Behaviour
{
    protected override void Update(float deltaTime)
    {
        NativeWorld.TranslateEntity(EntityId, 2.0f * deltaTime, 0.0f, 0.0f);
    }
}

public static class MoveScriptBootstrap
{
    private static readonly List<MoveScript> ActiveScripts = new();

    public static int RegisterNative(IntPtr apiPtr, int apiSize)
    {
        if (apiPtr == IntPtr.Zero || apiSize < Marshal.SizeOf<NativeScriptApi>())
        {
            return 1;
        }

        var api = Marshal.PtrToStructure<NativeScriptApi>(apiPtr)!;
        NativeWorld.Bind(api);
        return 0;
    }

    public static int StartEntity(IntPtr entityPtr, int _)
    {
        var entityId = (uint)entityPtr.ToInt64();
        var script = new MoveScript();
        script.EntityId = entityId;
        script.InvokeAwake();
        ActiveScripts.Add(script);
        return 0;
    }

    public static int UpdateAll(IntPtr dtPtr, int _)
    {
        if (dtPtr == IntPtr.Zero)
        {
            return 1;
        }

        var dt = Marshal.PtrToStructure<float>(dtPtr);
        foreach (var script in ActiveScripts)
        {
            script.InvokeUpdate(dt);
        }

        return 0;
    }

    public static int Clear(IntPtr _, int __)
    {
        ActiveScripts.Clear();
        return 0;
    }
}

public static class Program
{
    public static int Main() => 0;
}