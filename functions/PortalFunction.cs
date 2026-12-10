using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Mvc;
using Microsoft.Azure.Functions.Worker;

namespace PlantPager.Functions;

// Serves the web portal: portal.html plus the files next to it in wwwroot (like bluetooth.js).
// The files hold no secrets, so anyone may load them; the server key is typed in the browser
// and kept there, and every call the page makes still needs that key.
public class PortalFunction
{
    private static readonly string Folder = Path.Combine(AppContext.BaseDirectory, "wwwroot");

    private static readonly Dictionary<string, string> Types = new()
    {
        [".html"] = "text/html; charset=utf-8",
        [".js"] = "text/javascript; charset=utf-8",
    };

    [Function("Portal")]
    public async Task<IActionResult> Portal(
        [HttpTrigger(AuthorizationLevel.Anonymous, "get", Route = "portal/{file?}")] HttpRequest req,
        string? file)
    {
        file ??= "portal.html";
        // Only plain file names from wwwroot, so nobody can ask for ../local.settings.json.
        var path = Path.Combine(Folder, Path.GetFileName(file));
        if (!Types.TryGetValue(Path.GetExtension(path), out var type) || !File.Exists(path))
            return new NotFoundResult();

        return new ContentResult { Content = await File.ReadAllTextAsync(path), ContentType = type };
    }
}
