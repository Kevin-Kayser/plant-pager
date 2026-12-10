using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Mvc;
using Microsoft.Azure.Functions.Worker;

namespace PlantPager.Functions;

// Serves the web portal: one HTML page that talks to the same /api routes as the pagers.
// The page itself holds no secrets, so anyone may load it; the server key is typed in
// the browser and kept there, and every call it makes still needs that key.
public class PortalFunction
{
    private static readonly string PagePath = Path.Combine(AppContext.BaseDirectory, "wwwroot", "portal.html");

    [Function("Portal")]
    public async Task<IActionResult> Portal(
        [HttpTrigger(AuthorizationLevel.Anonymous, "get", Route = "portal")] HttpRequest req)
        => new ContentResult
        {
            Content = await File.ReadAllTextAsync(PagePath),
            ContentType = "text/html; charset=utf-8",
        };
}
