using VyshKat.Domain;

namespace VyshKat.Application;

public sealed class DefaultServiceCenter : IServiceCenter
{
    private const double MaxDailyEnergyKwh = 5.0;

    public InspectionResult Inspect(ITransport transport)
    {
        ArgumentNullException.ThrowIfNull(transport);

        if (string.IsNullOrWhiteSpace(transport.InventoryNumber))
            return InspectionResult.Reject("There is no inventory number");

        if (transport.NoviceSimplicity is < 1 or > 10)
            return InspectionResult.Reject("Simplicity must be between 1 and 10");

        if (transport is IEnergyConsumer energyConsumer &&
            energyConsumer.DailyEnergyConsumptionKwh > MaxDailyEnergyKwh)
        {
            return InspectionResult.Reject(
                $"Daily consuming {energyConsumer.DailyEnergyConsumptionKwh:F2} kwh " +
                $"exceeds the limit {MaxDailyEnergyKwh:F2} kwh.");
        }

        return InspectionResult.Accept();
    }
}