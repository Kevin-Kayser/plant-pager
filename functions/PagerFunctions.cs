using System.Text.Json;
using System.Text.RegularExpressions;
using Microsoft.AspNetCore.Http;
using Microsoft.AspNetCore.Mvc;
using Microsoft.Azure.Functions.Worker;
using Microsoft.Extensions.Configuration;

namespace PlantPager.Functions;

// Routes live under /api (Functions default prefix).
// AuthorizationLevel.Function = caller must send a function key in the x-functions-key header.
public class PagerFunctions(PagerStore store, IConfiguration config)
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

        var from = body.From.Trim();
        var text = body.Text.Trim();
        var buzz = SaysSecretPhrase(text) ? await PickSomeoneElseAsync(from) : null;
        var msg = await store.AddMessageAsync(from, body.City?.Trim() ?? "", text, buzz);
        return new OkObjectResult(msg);
    }

    // Easter egg: a message containing the secret phrase makes one random other pager play a sound.
    // The phrase is the app setting "SecretPhrase", so it isn't in the code. Capitals, punctuation and
    // extra spaces don't matter. No setting means no easter egg.
    private bool SaysSecretPhrase(string text)
    {
        var phrase = Simplify(config["SecretPhrase"] ?? "");
        return phrase.Length > 0 && $" {Simplify(text)} ".Contains($" {phrase} ");
    }

    // "Hello,  WORLD!" -> "hello world"
    private static string Simplify(string s) =>
        Regex.Replace(s.ToLowerInvariant(), "[^a-z0-9]+", " ").Trim();

    // A pager that's online right now, other than the sender. Pagers check in at least once a minute,
    // so "seen in the last 2 minutes" means switched on and connected. Nobody else online: no sound.
    private async Task<string?> PickSomeoneElseAsync(string from)
    {
        var others = (await store.GetOnlineNamesAsync(TimeSpan.FromMinutes(2)))
            .Where(name => !name.Equals(from, StringComparison.OrdinalIgnoreCase)).ToList();
        return others.Count == 0 ? null : others[Random.Shared.Next(others.Count)];
    }

    [Function("GetMessages")]
    public async Task<IActionResult> GetMessages(
        [HttpTrigger(AuthorizationLevel.Function, "get", Route = "messages")] HttpRequest req)
    {
        long.TryParse(req.Query["since"], out var since);
        var take = int.TryParse(req.Query["take"], out var t) ? Math.Clamp(t, 1, 50) : 20;
        // Pagers add ?me=<their name> so the server knows they're online (the web portal doesn't).
        var me = req.Query["me"].ToString().Trim();
        if (me.Length > 0) await store.MarkSeenAsync(me);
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
