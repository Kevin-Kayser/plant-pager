# Plant Pager

A Cardputer messaging + status board for two offices, backed by a .NET 11 Azure Functions app and Table Storage.

```
[Cardputer, City A] --guest Wi-Fi / HTTPS--> [Azure Functions + Table Storage] <--HTTPS-- [Cardputer, City B]
```

## Getting started

To change what your Cardputer does, you only need the firmware:

1. Install [PlatformIO](https://platformio.org/install) and clone this repo.
2. Copy `firmware/src/config.example.h` to `firmware/src/config.h` and fill in the Wi-Fi, server URL and key.
   Git ignores `config.h`, so your passwords stay on your PC.
3. Plug in the Cardputer over USB-C, then run `cd firmware` and `pio run -t upload`.
   The first build downloads several GB and takes about 10 minutes; later ones are much faster.

Then pick something from ["Your first change" ideas](#your-first-change-ideas). To run the server yourself, see Backend below.

## Backend (functions/)

**Local run** (needs the .NET 11 SDK, Azure Functions Core Tools, and Azurite for local storage):

```bash
cd functions
cp local.settings.example.json local.settings.json
azurite --silent &          # or the Azurite VS Code extension
func start                  # or: dotnet run
```

`func start` skips key checks locally. Use `func start --enableAuth` to test them.

**Deploy:**

1. Create a Function App on the **Flex Consumption** plan, runtime **.NET 11 (isolated)**.
   (Linux Consumption doesn't support .NET 10+.)
2. Add app setting `PagerTables` = connection string of a storage account (can be the same one the app uses).
3. Publish: `func azure functionapp publish <app-name>` (or VS / GitHub Actions).
4. Copy the **default host key** (Function App → App keys) into the firmware's `config.h`.

| Method | Route | Auth | Purpose |
|---|---|---|---|
| GET  | /api/health | none | Up check |
| POST | /api/messages | key | `{ from, city, text }` (text trimmed to 140 chars) |
| GET  | /api/messages?since={id}&take={n} | key | Messages after id (`since=0` → last 24h) |
| PUT  | /api/status/{name} | key | `{ city, status }` |
| GET  | /api/status | key | Everyone's status |
| GET  | /api/ticker | key | Placeholder numbers — wire up to real data |

Quick test:

```bash
curl -H "x-functions-key: $KEY" -H "Content-Type: application/json" \
     -d '{"from":"Kevin","city":"GR","text":"coffee?"}' https://<app>.azurewebsites.net/api/messages
curl -H "x-functions-key: $KEY" "https://<app>.azurewebsites.net/api/messages?since=0"
```

### Optional: Supabase keep-alive

`SupabaseKeepAlive` runs twice a day (00:17 and 12:17 UTC) and does a tiny `SELECT` against each configured
free-plan Supabase project, so they don't auto-pause for inactivity. It's a no-op until configured.

1. In each Supabase project, create a table, e.g.
   ```sql
   create table keepalive (id int primary key);
   insert into keepalive values (1);
   alter table keepalive enable row level security;
   create policy "read keepalive" on keepalive for select using (true);
   ```
2. Add app settings (repeat with `__1__`, `__2__` for more projects):
   `Supabase__Projects__0__Name`, `Supabase__Projects__0__Url` (`https://<ref>.supabase.co`),
   `Supabase__Projects__0__ApiKey` (anon/publishable key), `Supabase__Projects__0__Table` (`keepalive`).

Supabase says a few requests a day *usually* prevents pausing but doesn't guarantee it — check the logs occasionally.

## Firmware (firmware/)

1. Copy `firmware/src/config.example.h` to `config.h`: Wi-Fi, Function App URL, host key.
2. For the first bench test leave `PAGER_TLS_INSECURE` on. Before gifting, paste the root CA into `ROOT_CA`
   and comment out `PAGER_TLS_INSECURE`.
3. `cd firmware && pio run -t upload`
4. First boot asks for name and city (saved in flash). Hold **G0** while powering on to reset them.

Keys: **Tab** switches screens · **Enter** sends · **1–4** set status on the board.

## "Your first change" ideas

- Change the new-message beep in `pollMessages()`.
- Add a fifth status to `STATUSES[]`.
- Make `GetTicker` return real numbers.
- Use the ADV's IMU: shake to send "ok!".
- Add a timer function that deletes messages older than 30 days.
