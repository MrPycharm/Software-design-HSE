using VyshKat.Domain;

namespace VyshKat.Application;

public sealed class FleetService
{
    private readonly IServiceCenter _serviceCenter;
    private readonly List<ITransport> _transports = new();
    private readonly List<IInventoryItem> _things = new();

    public FleetService(IServiceCenter serviceCenter)
    {
        _serviceCenter = serviceCenter ?? throw new ArgumentNullException(nameof(serviceCenter));
    }

    public IReadOnlyList<ITransport> Transports => _transports;
    public IReadOnlyList<IInventoryItem> Things => _things;

    public InspectionResult AddTransport(ITransport transport)
    {
        ArgumentNullException.ThrowIfNull(transport);

        var inspection = _serviceCenter.Inspect(transport);

        if (inspection.Accepted)
            _transports.Add(transport);

        return inspection;
    }

    public void AddThing(IInventoryItem thing)
    {
        ArgumentNullException.ThrowIfNull(thing);
        _things.Add(thing);
    }

    public int TransportCount => _transports.Count;
    public int ThingCount => _things.Count;

    public double TotalDailyEnergyKwh =>
        _transports.OfType<IEnergyConsumer>().Sum(x => x.DailyEnergyConsumptionKwh) +
        _things.OfType<IEnergyConsumer>().Sum(x => x.DailyEnergyConsumptionKwh);

    public IEnumerable<ITransport> GetTransportsForNovices() =>
        _transports.Where(t => t.IsSuitableForNovice);

    public IEnumerable<IInventoryItem> GetAllInventoryItems() =>
        _transports.Cast<IInventoryItem>().Concat(_things);
}