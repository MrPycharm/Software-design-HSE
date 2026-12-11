namespace VyshKat.Domain;

public abstract class Thing : IInventoryItem
{
    protected Thing(string inventoryNumber, string name)
    {
        if (string.IsNullOrWhiteSpace(inventoryNumber))
            throw new ArgumentException("Inventory number is required", nameof(inventoryNumber));

        if (string.IsNullOrWhiteSpace(name))
            throw new ArgumentException("You have to name it", nameof(name));

        InventoryNumber = inventoryNumber;
        Name = name;
    }

    public string InventoryNumber { get; }
    public string Name { get; }
}

public sealed class Helmet : Thing
{
    public Helmet(string inventoryNumber, string name)
        : base(inventoryNumber, name)
    {
    }
}

public sealed class DockStation : Thing
{
    public DockStation(string inventoryNumber, string name)
        : base(inventoryNumber, name)
    {
    }
}

public sealed class ChargingStation : Thing, IEnergyConsumer
{
    public ChargingStation(
        string inventoryNumber,
        string name,
        double dailyEnergyConsumptionKwh)
        : base(inventoryNumber, name)
    {
        if (dailyEnergyConsumptionKwh < 0)
            throw new ArgumentOutOfRangeException(
                nameof(dailyEnergyConsumptionKwh),
                "Daily energy consumption cannot be under 0");

        DailyEnergyConsumptionKwh = dailyEnergyConsumptionKwh;
    }

    public double DailyEnergyConsumptionKwh { get; }
}