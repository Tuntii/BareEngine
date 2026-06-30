# Third-party dependencies

Vendored single-header and library dependencies for BareEngine.

| Dependency | Version | Location | License |
|------------|---------|----------|---------|
| doctest    | 2.4.11  | `doctest/doctest.h` | MIT |
| Dear ImGui | docking | `imgui/` | MIT |
| nlohmann/json | 3.x | `nlohmann/json.hpp` | MIT |
| .NET hosting headers | 8.0.20 | `dotnet-host/include/` (nethost.h, hostfxr.h, coreclr_delegates.h) | MIT |

**Note:** `nethost.lib` / `nethost.dll` are taken from the installed .NET SDK host pack at build time
(`Microsoft.NETCore.App.Host.win-x64`); they are not vendored in this repository. `nethost.dll` is
copied next to executables that host CoreCLR.