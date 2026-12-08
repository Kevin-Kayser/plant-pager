using System.Text;
using System.Text.Json;
using System.Threading.Channels;
using Plugin.BLE;
using Plugin.BLE.Abstractions.Contracts;
using Plugin.BLE.Abstractions.EventArgs;

namespace PagerBridge;

/// <summary>
/// Talks to a pager over Bluetooth and passes its requests on to the server.
/// Both sides send lines of JSON; see ble_link.cpp in the firmware.
/// </summary>
public class PagerLink
{
    // These must match ble_link.cpp.
    private static readonly Guid ServiceId = Guid.Parse("7a1f0001-5b0e-4d0c-9a55-3f2b6c8d1e20");
    private static readonly Guid ToAppId = Guid.Parse("7a1f0002-5b0e-4d0c-9a55-3f2b6c8d1e20");
    private static readonly Guid FromAppId = Guid.Parse("7a1f0003-5b0e-4d0c-9a55-3f2b6c8d1e20");

    private static readonly JsonSerializerOptions Json = new(JsonSerializerDefaults.Web);
    private static readonly HttpClient Http = new() { Timeout = TimeSpan.FromSeconds(12) };

    private readonly IAdapter _adapter = CrossBluetoothLE.Current.Adapter;

    private record PagerRequest(int Id, string Method, string Path, string? Body);
    private record PagerReply(int Id, int Code, string Body);

    /// <summary>Short progress messages for the screen.</summary>
    public event Action<string>? Log;

    /// <summary>Looks for pagers nearby for about 8 seconds.</summary>
    public async Task<List<IDevice>> FindPagersAsync()
    {
        if (!CrossBluetoothLE.Current.IsOn)
            throw new InvalidOperationException("Turn on Bluetooth first.");

        _adapter.ScanTimeout = 8000;
        await _adapter.StartScanningForDevicesAsync([ServiceId]);
        return _adapter.DiscoveredDevices.ToList();
    }

    /// <summary>Stays connected to the pager, reconnecting when needed, until cancelled.</summary>
    public async Task RunAsync(IDevice pager, string server, string key, CancellationToken stop)
    {
        while (!stop.IsCancellationRequested)
        {
            try
            {
                await ServeAsync(pager, server, key, stop);
            }
            catch (OperationCanceledException) when (stop.IsCancellationRequested) { }
            catch (Exception ex)
            {
                Log?.Invoke($"Connection problem: {ex.Message}");
            }

            try { await _adapter.DisconnectDeviceAsync(pager); } catch { /* already gone */ }
            if (stop.IsCancellationRequested) break;

            Log?.Invoke("Trying again in 5 seconds...");
            try { await Task.Delay(5000, stop); } catch (OperationCanceledException) { }
        }
        Log?.Invoke("Stopped.");
    }

    private async Task ServeAsync(IDevice pager, string server, string key, CancellationToken stop)
    {
        // Cancelled when the user stops or the pager goes away.
        using var session = CancellationTokenSource.CreateLinkedTokenSource(stop);
        void OnGone(object? sender, DeviceEventArgs e)
        {
            if (e.Device.Id == pager.Id) session.Cancel();
        }
        _adapter.DeviceDisconnected += OnGone;
        _adapter.DeviceConnectionLost += OnLost;
        void OnLost(object? sender, DeviceErrorEventArgs e) => OnGone(sender, e);

        ICharacteristic? toApp = null;
        var lines = Channel.CreateUnbounded<string>();
        var partial = new List<byte>();
        void OnData(object? sender, CharacteristicUpdatedEventArgs e)
        {
            foreach (var b in e.Characteristic.Value)
            {
                if (b != '\n') { partial.Add(b); continue; }
                lines.Writer.TryWrite(Encoding.UTF8.GetString(partial.ToArray()));
                partial.Clear();
            }
        }

        try
        {
            Log?.Invoke($"Connecting to {pager.Name}...");
            await _adapter.ConnectToDeviceAsync(pager, cancellationToken: session.Token);
            var mtu = await pager.RequestMtuAsync(185);
            var pieceSize = Math.Clamp(mtu - 3, 20, 180);

            var service = await pager.GetServiceAsync(ServiceId, session.Token)
                ?? throw new InvalidOperationException("This device isn't a Plant Pager.");
            toApp = await service.GetCharacteristicAsync(ToAppId);
            var fromApp = await service.GetCharacteristicAsync(FromAppId);

            await SayHelloAsync(fromApp, session.Token);
            toApp.ValueUpdated += OnData;
            await toApp.StartUpdatesAsync(session.Token);
            Log?.Invoke($"Connected to {pager.Name}.");

            await foreach (var line in lines.Reader.ReadAllAsync(session.Token))
            {
                var request = ParseRequest(line);
                if (request is null) continue;

                var reply = await ForwardAsync(request, server, key, session.Token);
                Log?.Invoke($"{request.Method} {request.Path.Split('?')[0]} -> {reply.Code}");

                // Starts with a line break too, so a half-received reply can't spoil this one.
                var data = Encoding.UTF8.GetBytes("\n" + JsonSerializer.Serialize(reply, Json) + "\n");
                foreach (var piece in data.Chunk(pieceSize))
                    await WriteAsync(fromApp, piece, session.Token);
            }
        }
        catch (OperationCanceledException) when (!stop.IsCancellationRequested)
        {
            Log?.Invoke("The pager disconnected.");
        }
        finally
        {
            if (toApp is not null) toApp.ValueUpdated -= OnData;
            _adapter.DeviceDisconnected -= OnGone;
            _adapter.DeviceConnectionLost -= OnLost;
        }
    }

    /// <summary>The first write makes the phone or PC ask for the pairing code, so allow a minute for that.</summary>
    private async Task SayHelloAsync(ICharacteristic fromApp, CancellationToken stop)
    {
        for (var attempt = 1; ; attempt++)
        {
            try
            {
                await WriteAsync(fromApp, "\n"u8.ToArray(), stop);
                return;
            }
            catch (Exception ex) when (ex is not OperationCanceledException && attempt < 20)
            {
                if (attempt == 1) Log?.Invoke("Waiting for pairing. The code is on the pager's Settings screen.");
                await Task.Delay(3000, stop);
            }
        }
    }

    private static async Task WriteAsync(ICharacteristic characteristic, byte[] data, CancellationToken stop)
    {
        var result = await characteristic.WriteAsync(data, stop);
        if (result != 0) throw new InvalidOperationException($"Bluetooth write failed ({result}). Is the pager paired?");
    }

    private static PagerRequest? ParseRequest(string line)
    {
        try { return JsonSerializer.Deserialize<PagerRequest>(line, Json); }
        catch (JsonException) { return null; }
    }

    private static async Task<PagerReply> ForwardAsync(PagerRequest request, string server, string key, CancellationToken stop)
    {
        if (!IsAllowed(request)) return new PagerReply(request.Id, 403, "");
        try
        {
            using var message = new HttpRequestMessage(new HttpMethod(request.Method), $"{server.TrimEnd('/')}/api{request.Path}");
            message.Headers.Add("x-functions-key", key);
            if (!string.IsNullOrEmpty(request.Body))
                message.Content = new StringContent(request.Body, Encoding.UTF8, "application/json");

            using var response = await Http.SendAsync(message, stop);
            return new PagerReply(request.Id, (int)response.StatusCode, await response.Content.ReadAsStringAsync(stop));
        }
        catch (Exception ex) when (ex is HttpRequestException or TaskCanceledException && !stop.IsCancellationRequested)
        {
            return new PagerReply(request.Id, 503, "");   // no internet, or the server didn't answer
        }
    }

    /// <summary>The app adds the server key, so only pass on the calls a pager really makes.</summary>
    private static bool IsAllowed(PagerRequest request)
    {
        if (request.Path is null || request.Path.Contains("..")) return false;
        var path = request.Path.Split('?')[0];
        return request.Method switch
        {
            "GET" => path is "/messages" or "/status" or "/ticker",
            "POST" => path is "/messages",
            "PUT" => path.StartsWith("/status/"),
            _ => false,
        };
    }
}
