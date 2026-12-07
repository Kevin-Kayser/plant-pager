using Microsoft.Azure.Functions.Worker;
using Microsoft.Extensions.Logging;
using Microsoft.Extensions.Options;

namespace PlantPager.Functions;

public class SupabaseProject
{
    public string Name { get; set; } = "";
    public string Url { get; set; } = "";      // https://<ref>.supabase.co
    public string ApiKey { get; set; } = "";   // anon/publishable key is enough if the table allows SELECT
    public string Table { get; set; } = "keepalive";
}

public class SupabaseOptions
{
    public List<SupabaseProject> Projects { get; set; } = [];
}

/// <summary>
/// Keeps free-plan Supabase projects from pausing by running a real query
/// (Supabase looks at database activity, not just HTTP hits) twice a day.
/// Does nothing if no projects are configured.
/// </summary>
public class SupabaseKeepAlive(IHttpClientFactory httpFactory, IOptions<SupabaseOptions> options, ILogger<SupabaseKeepAlive> log)
{
    [Function("SupabaseKeepAlive")]
    public async Task Run([TimerTrigger("0 17 */12 * * *")] TimerInfo timer)
    {
        var projects = options.Value.Projects.Where(p => !string.IsNullOrWhiteSpace(p.Url)).ToList();
        if (projects.Count == 0)
        {
            log.LogInformation("Supabase keep-alive: no projects configured, skipping.");
            return;
        }

        var http = httpFactory.CreateClient("supabase");
        foreach (var p in projects)
        {
            var url = $"{p.Url.TrimEnd('/')}/rest/v1/{p.Table}?select=*&limit=1";
            using var req = new HttpRequestMessage(HttpMethod.Get, url);
            req.Headers.Add("apikey", p.ApiKey);
            req.Headers.Add("Authorization", $"Bearer {p.ApiKey}");

            try
            {
                using var res = await http.SendAsync(req);
                if (res.IsSuccessStatusCode)
                    log.LogInformation("Supabase keep-alive OK: {Project}", p.Name);
                else
                    log.LogWarning("Supabase keep-alive {Project} returned {Status}: {Body}",
                        p.Name, (int)res.StatusCode, await res.Content.ReadAsStringAsync());
            }
            catch (Exception ex)
            {
                log.LogError(ex, "Supabase keep-alive failed for {Project}", p.Name);
            }
        }
    }
}
