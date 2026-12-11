namespace VyshKat.Domain;

public interface IInventoryItem
{
    string InventoryNumber { get; }
    string Name { get; }
}

public interface IEnergyConsumer
{
    double DailyEnergyConsumptionKwh { get; }
}

public interface ITransport : IInventoryItem
{
    int NoviceSimplicity { get; }
    bool IsSuitableForNovice => NoviceSimplicity >= 6;
}