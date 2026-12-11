namespace VyshKat.Domain;

public abstract class Transport : ITransport
{
    protected Transport(string inventoryNumber, string name, int noviceSimplicity)
    {
        if (string.IsNullOrWhiteSpace(inventoryNumber))
            throw new ArgumentException("Inventory number is required", nameof(inventoryNumber));

        if (string.IsNullOrWhiteSpace(name))
            throw new ArgumentException("You have to name it", nameof(name));

        if (noviceSimplicity is < 1 or > 10)
            throw new ArgumentOutOfRangeException(
                nameof(noviceSimplicity),
                "Simplicity must be between 1 and 10");

        InventoryNumber = inventoryNumber;
        Name = name;
        NoviceSimplicity = noviceSimplicity;
    }

    public string InventoryNumber { get; }
    public string Name { get; }
    public int NoviceSimplicity { get; }
}

public abstract class ElectricTransport : Transport, IEnergyConsumer
{
    protected ElectricTransport(
        string inventoryNumber,
        string name,
        double dailyEnergyConsumptionKwh,
        int noviceSimplicity)
        : base(inventoryNumber, name, noviceSimplicity)
    {
        if (dailyEnergyConsumptionKwh < 0)
            throw new ArgumentOutOfRangeException(
                nameof(dailyEnergyConsumptionKwh),
                "Daily energy consumption cannot be under 0");

        DailyEnergyConsumptionKwh = dailyEnergyConsumptionKwh;
    }

    public double DailyEnergyConsumptionKwh { get; }
}

public sealed class Scooter : ElectricTransport
{
    public Scooter(
        string inventoryNumber,
        string name,
        double dailyEnergyConsumptionKwh,
        int noviceSimplicity)
        : base(inventoryNumber, name, dailyEnergyConsumptionKwh, noviceSimplicity)
    {
    }
}

public sealed class ElectricBike : ElectricTransport
{
    public ElectricBike(
        string inventoryNumber,
        string name,
        double dailyEnergyConsumptionKwh,
        int noviceSimplicity)
        : base(inventoryNumber, name, dailyEnergyConsumptionKwh, noviceSimplicity)
    {
    }
}

public sealed class Bicycle : Transport
{
    public Bicycle(string inventoryNumber, string name, int noviceSimplicity)
        : base(inventoryNumber, name, noviceSimplicity)
    {
    }
}