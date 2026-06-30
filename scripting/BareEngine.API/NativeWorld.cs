using System.Runtime.InteropServices;

namespace BareEngine.API;

[StructLayout(LayoutKind.Sequential)]
public struct NativeScriptApi
{
    public IntPtr TranslateEntity;
}

[UnmanagedFunctionPointer(CallingConvention.Cdecl)]
public delegate void TranslateEntityDelegate(uint entityId, float dx, float dy, float dz);

public static class NativeWorld
{
    private static TranslateEntityDelegate? translateEntity;

    public static void Bind(NativeScriptApi api)
    {
        if (api.TranslateEntity == IntPtr.Zero)
        {
            return;
        }

        translateEntity = Marshal.GetDelegateForFunctionPointer<TranslateEntityDelegate>(api.TranslateEntity);
    }

    public static void TranslateEntity(uint entityId, float dx, float dy, float dz)
    {
        translateEntity?.Invoke(entityId, dx, dy, dz);
    }
}