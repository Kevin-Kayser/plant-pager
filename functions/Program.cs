using Azure.Data.Tables;
using Microsoft.Azure.Functions.Worker.Builder;
using Microsoft.Extensions.Configuration;
using Microsoft.Extensions.DependencyInjection;
using Microsoft.Extensions.Hosting;
using PlantPager.Functions;

var builder = FunctionsApplication.CreateBuilder(args);

// ASP.NET Core integration: functions take HttpRequest and return IActionResult.
builder.ConfigureFunctionsWebApplication();

// Table Storage for messages + statuses (function instances are stateless).
var tablesConnection = builder.Configuration["PagerTables"]
    ?? throw new InvalidOperationException("App setting 'PagerTables' (storage connection string) is required.");
builder.Services.AddSingleton(new TableServiceClient(tablesConnection));
builder.Services.AddSingleton<PagerStore>();

// Optional Supabase keep-alive.
builder.Services.Configure<SupabaseOptions>(builder.Configuration.GetSection("Supabase"));
builder.Services.AddHttpClient("supabase", c => c.Timeout = TimeSpan.FromSeconds(20));

builder.Build().Run();
