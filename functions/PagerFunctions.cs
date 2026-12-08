using System.Text.Json;
using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Mvc;
using Microsoft.Azure.Functions.Worker;

namespace PlantPager.Functions;

// Routes live under /api (Functions default prefix).
// AuthorizationLevel.Function = caller must send a function key in the x-functions-key header.
public class PagerFunctions(PagerStore store)
{
    [Function("Health")]
    public IActionResult Health(
        [HttpTrigger(AuthorizationLevel.Anonymous, "get", Route = "health")] HttpRequest req)
        => new OkObjectResult(new { ok = true, utc = DateTime.UtcNow });

    [Function("PostMessage")]
    public async Task<IActionResult> PostMessage(
        [HttpTrigger(AuthorizationLevel.Function, "post", Route = "messages")] HttpRequest req)
    {
        var body = await ReadJsonAsync<NewMessage>(req);
        if (body is null || string.IsNullOrWhiteSpace(body.From) || string.IsNullOrWhiteSpace(body.Text))
            return new BadRequestObjectResult("from and text are required");

        var msg = await store.AddMessageAsync(body.From.Trim(), body.City?.Trim() ?? "", body.Text.Trim());
        return new OkObjectResult(msg);
    }

    [Function("GetMessages")]
    public async Task<IActionResult> GetMessages(
        [HttpTrigger(AuthorizationLevel.Function, "get", Route = "messages")] HttpRequest req)
    {
        long.TryParse(req.Query["since"], out var since);
        var take = int.TryParse(req.Query["take"], out var t) ? Math.Clamp(t, 1, 50) : 20;
        return new OkObjectResult(await store.GetMessagesSinceAsync(since, take));
    }

    [Function("SetStatus")]
    public async Task<IActionResult> SetStatus(
        [HttpTrigger(AuthorizationLevel.Function, "put", Route = "status/{name}")] HttpRequest req,
        string name)
    {
        var body = await ReadJsonAsync<StatusUpdate>(req);
        if (body is null)
            return new BadRequestObjectResult("send city and status as JSON");

        var status = await store.SetStatusAsync(
            name.Trim(), body.City?.Trim() ?? "", body.Status?.Trim() ?? "Available");
        return new OkObjectResult(status);
    }

    [Function("GetStatus")]
    public async Task<IActionResult> GetStatus(
        [HttpTrigger(AuthorizationLevel.Function, "get", Route = "status")] HttpRequest req)
        => new OkObjectResult(await store.GetStatusesAsync());

    // Returns null instead of failing with a 500 when the request body isn't valid JSON.
    private static async Task<T?> ReadJsonAsync<T>(HttpRequest req) where T : class
    {
        try { return await req.ReadFromJsonAsync<T>(); }
        catch (Exception ex) when (ex is JsonException or InvalidOperationException) { return null; }
    }

    // Extension point: swap in real, safe-to-share production numbers.
    [Function("GetTicker")]
    public IActionResult GetTicker(
        [HttpTrigger(AuthorizationLevel.Function, "get", Route = "ticker")] HttpRequest req)
        => new OkObjectResult(new[]
        {
            new TickerItem("Shipped today", "—"),
            new TickerItem("Open orders", "—"),
        });
}
