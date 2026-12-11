using Microsoft.Extensions.DependencyInjection;
using VyshKat.Application;
using VyshKat.Domain;
using Xunit;

namespace VyshKat.Tests;

public sealed class FleetServiceTests
{
    [Fact]
    public void AddTransport_WhenInspectionAccepts_AddsTransport()
    {
        var fleet = new FleetService(new FakeServiceCenter(_ => InspectionResult.Accept("ok")));
        var scooter = new Scooter("S-1", "Scooter", 1.0, 8);

        var result = fleet.AddTransport(scooter);

        Assert.True(result.Accepted);
        Assert.Single(fleet.Transports);
    }

    [Fact]
    public void AddTransport_WhenInspectionRejects_DoesNotAddTransport()
    {
        var fleet = new FleetService(new FakeServiceCenter(_ => InspectionResult.Reject("bad")));
        var scooter = new Scooter("S-1", "Scooter", 1.0, 8);

        var result = fleet.AddTransport(scooter);

        Assert.False(result.Accepted);
        Assert.Empty(fleet.Transports);
    }

    [Fact]
    public void TotalDailyEnergy_IncludesEnergyConsumingTransportsAndThings()
    {
        var fleet = new FleetService(new FakeServiceCenter(_ => InspectionResult.Accept()));

        fleet.AddTransport(new Scooter("S-1", "Scooter", 1.2, 8));
        fleet.AddTransport(new Bicycle("B-1", "Bike", 7));
        fleet.AddThing(new ChargingStation("C-1", "Charger", 3.5));

        Assert.Equal(4.7, fleet.TotalDailyEnergyKwh, 5);
    }

    [Fact]
    public void GetTransportsForNovices_ReturnsOnlySimplicityAtLeast6()
    {
        var fleet = new FleetService(new FakeServiceCenter(_ => InspectionResult.Accept()));

        fleet.AddTransport(new Scooter("S-1", "Scooter", 1.2, 8));
        fleet.AddTransport(new ElectricBike("E-1", "E-bike", 2.0, 5));
        fleet.AddTransport(new Bicycle("B-1", "Bike", 7));

        var result = fleet.GetTransportsForNovices().ToList();

        Assert.Equal(2, result.Count);
        Assert.Contains(result, t => t.InventoryNumber == "S-1");
        Assert.Contains(result, t => t.InventoryNumber == "B-1");
        Assert.DoesNotContain(result, t => t.InventoryNumber == "E-1");
    }

    [Fact]
    public void GetAllInventoryItems_ContainsTransportsAndThings()
    {
        var fleet = new FleetService(new FakeServiceCenter(_ => InspectionResult.Accept()));

        fleet.AddTransport(new Scooter("S-1", "Scooter", 1.2, 8));
        fleet.AddThing(new Helmet("H-1", "Helmet"));

        var numbers = fleet.GetAllInventoryItems()
            .Select(i => i.InventoryNumber)
            .ToList();

        Assert.Contains("S-1", numbers);
        Assert.Contains("H-1", numbers);
    }

    [Fact]
    public void DefaultServiceCenter_RejectsTooHighDailyEnergy()
    {
        var center = new DefaultServiceCenter();
        var scooter = new Scooter("S-BAD", "Bad scooter", 7.5, 9);

        var result = center.Inspect(scooter);

        Assert.False(result.Accepted);
    }

    [Fact]
    public void DiContainer_CanReplaceServiceCenter()
    {
        var services = new ServiceCollection();

        services.AddSingleton<IServiceCenter>(
            new FakeServiceCenter(_ => InspectionResult.Reject("fake")));

        services.AddSingleton<FleetService>();

        using var provider = services.BuildServiceProvider();
        var fleet = provider.GetRequiredService<FleetService>();

        var result = fleet.AddTransport(new Scooter("S-1", "Scooter", 1.0, 8));

        Assert.False(result.Accepted);
        Assert.Empty(fleet.Transports);
    }

    private sealed class FakeServiceCenter : IServiceCenter
    {
        private readonly Func<ITransport, InspectionResult> _rule;

        public FakeServiceCenter(Func<ITransport, InspectionResult> rule)
        {
            _rule = rule;
        }

        public InspectionResult Inspect(ITransport transport)
        {
            return _rule(transport);
        }
    }
}