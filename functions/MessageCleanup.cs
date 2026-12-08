using Microsoft.Azure.Functions.Worker;
using Microsoft.Extensions.Logging;

namespace PlantPager.Functions;

/// <summary>Deletes messages older than 30 days, once a day.</summary>
public class MessageCleanup(PagerStore store, ILogger<MessageCleanup> log)
{
    private const int KeepDays = 30;

    [Function("MessageCleanup")]
    public async Task Run([TimerTrigger("0 30 8 * * *")] TimerInfo timer)   // 08:30 UTC
    {
        var deleted = await store.DeleteMessagesBeforeAsync(DateTimeOffset.UtcNow.AddDays(-KeepDays));
        log.LogInformation("Message cleanup: deleted {Count} old messages.", deleted);
    }
}
