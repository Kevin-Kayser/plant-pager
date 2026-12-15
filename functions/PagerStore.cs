using System.Collections.Concurrent;
using Azure;
using Azure.Data.Tables;

namespace PlantPager.Functions;

public record NewMessage(string From, string? City, string Text);
// Buzz: name of the pager that should play a surprise sound for this message (null for most messages).
public record Message(long Id, string From, string City, string Text, DateTime Utc, string? Buzz = null);
public record StatusUpdate(string? City, string? Status);
public record PersonStatus(string Name, string City, string Status, DateTime Utc);
public record TickerItem(string Label, string Value);

/// <summary>
/// Table Storage layout:
///   Messages: PK "msg",    RK = id zero-padded (so string order == numeric order)
///   Statuses: PK "status", RK = lower-cased name
///   Seen:     PK "seen",   RK = lower-cased name (when that pager last checked for messages)
/// Ids are time-based (unix ms * 1000 + random) so any instance can mint them without coordination.
/// </summary>
public class PagerStore
{
    private const string MsgPk = "msg";
    private const string StatusPk = "status";
    private const string SeenPk = "seen";
    private const int MaxText = 140;

    private readonly TableClient _messages;
    private readonly TableClient _statuses;
    private readonly TableClient _seen;
    private readonly ConcurrentDictionary<string, DateTime> _lastSeenWrite = new();
    private bool _created;

    public PagerStore(TableServiceClient service)
    {
        _messages = service.GetTableClient("PagerMessages");
        _statuses = service.GetTableClient("PagerStatuses");
        _seen = service.GetTableClient("PagerSeen");
    }

    private async Task EnsureTablesAsync()
    {
        if (_created) return;
        await _messages.CreateIfNotExistsAsync();
        await _statuses.CreateIfNotExistsAsync();
        await _seen.CreateIfNotExistsAsync();
        _created = true;
    }

    private static string Rk(long id) => id.ToString("D19");

    private static long NewId() =>
        DateTimeOffset.UtcNow.ToUnixTimeMilliseconds() * 1000 + Random.Shared.Next(0, 1000);

    private static long IdFor(DateTimeOffset t) => t.ToUnixTimeMilliseconds() * 1000;

    public async Task<Message> AddMessageAsync(string from, string city, string text, string? buzz = null)
    {
        await EnsureTablesAsync();
        if (text.Length > MaxText) text = text[..MaxText];

        var id = NewId();
        var now = DateTime.UtcNow;
        await _messages.AddEntityAsync(new TableEntity(MsgPk, Rk(id))
        {
            ["From"] = from,
            ["City"] = city,
            ["Text"] = text,
            ["Utc"] = now,
            ["Buzz"] = buzz,
        });
        return new Message(id, from, city, text, now, buzz);
    }

    /// <summary>since == 0 means "first poll": return recent history (last 24h).</summary>
    public async Task<List<Message>> GetMessagesSinceAsync(long since, int take)
    {
        await EnsureTablesAsync();
        if (since <= 0) since = IdFor(DateTimeOffset.UtcNow.AddHours(-24));

        var filter = TableClient.CreateQueryFilter($"PartitionKey eq {MsgPk} and RowKey gt {Rk(since)}");
        var results = new List<Message>();
        await foreach (var e in _messages.QueryAsync<TableEntity>(filter, maxPerPage: 200))
        {
            results.Add(new Message(
                long.Parse(e.RowKey),
                e.GetString("From") ?? "",
                e.GetString("City") ?? "",
                e.GetString("Text") ?? "",
                e.GetDateTime("Utc") ?? DateTime.UtcNow,
                e.GetString("Buzz")));
            if (results.Count >= 500) break; // safety valve
        }
        // Rows come back in RowKey order; keep the newest `take`.
        return results.Count > take ? results.Skip(results.Count - take).ToList() : results;
    }

    /// <summary>Deletes everything sent before the cutoff and returns how many messages that was.</summary>
    public async Task<int> DeleteMessagesBeforeAsync(DateTimeOffset cutoff)
    {
        await EnsureTablesAsync();
        var filter = TableClient.CreateQueryFilter($"PartitionKey eq {MsgPk} and RowKey lt {Rk(IdFor(cutoff))}");
        var deleted = 0;
        await foreach (var e in _messages.QueryAsync<TableEntity>(filter, select: ["PartitionKey", "RowKey"]))
        {
            await _messages.DeleteEntityAsync(e.PartitionKey, e.RowKey);
            deleted++;
        }
        return deleted;
    }

    /// <summary>Notes that this pager is online. Writes at most once a minute per name, to keep storage calls down.</summary>
    public async Task MarkSeenAsync(string name)
    {
        var key = name.ToLowerInvariant();
        var now = DateTime.UtcNow;
        if (_lastSeenWrite.TryGetValue(key, out var last) && now - last < TimeSpan.FromSeconds(50)) return;
        await EnsureTablesAsync();
        await _seen.UpsertEntityAsync(new TableEntity(SeenPk, key) { ["Name"] = name, ["Seen"] = now }, TableUpdateMode.Replace);
        _lastSeenWrite[key] = now;
    }

    /// <summary>Names of pagers that checked for messages within the given time.</summary>
    public async Task<List<string>> GetOnlineNamesAsync(TimeSpan within)
    {
        await EnsureTablesAsync();
        var cutoff = DateTimeOffset.UtcNow - within;
        var filter = TableClient.CreateQueryFilter($"PartitionKey eq {SeenPk} and Seen ge {cutoff}");
        var names = new List<string>();
        await foreach (var e in _seen.QueryAsync<TableEntity>(filter))
            names.Add(e.GetString("Name") ?? e.RowKey);
        return names;
    }

    public async Task<PersonStatus> SetStatusAsync(string name, string city, string status)
    {
        await EnsureTablesAsync();
        var now = DateTime.UtcNow;
        await _statuses.UpsertEntityAsync(new TableEntity(StatusPk, name.ToLowerInvariant())
        {
            ["Name"] = name,
            ["City"] = city,
            ["Status"] = status,
            ["Utc"] = now,
        }, TableUpdateMode.Replace);
        return new PersonStatus(name, city, status, now);
    }

    public async Task<List<PersonStatus>> GetStatusesAsync()
    {
        await EnsureTablesAsync();
        var list = new List<PersonStatus>();
        await foreach (var e in _statuses.QueryAsync<TableEntity>(e => e.PartitionKey == StatusPk))
        {
            list.Add(new PersonStatus(
                e.GetString("Name") ?? e.RowKey,
                e.GetString("City") ?? "",
                e.GetString("Status") ?? "Available",
                e.GetDateTime("Utc") ?? DateTime.UtcNow));
        }
        return list.OrderBy(s => s.City).ThenBy(s => s.Name).ToList();
    }
}
