using Microsoft.Extensions.DependencyInjection;
using VyshKat.Application;
using VyshKat.ConsoleUi;
using VyshKat.Domain;

var services = new ServiceCollection();

services.AddSingleton<IServiceCenter, DefaultServiceCenter>();
services.AddSingleton<FleetService>();
services.AddSingleton<ConsoleApp>();

using var provider = services.BuildServiceProvider();

var app = provider.GetRequiredService<ConsoleApp>();
app.Run(args);