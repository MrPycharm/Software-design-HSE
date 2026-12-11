using System.Globalization;
using VyshKat.Application;
using VyshKat.Domain;

namespace VyshKat.ConsoleUi;

public sealed class ConsoleApp
{
    private readonly FleetService _fleet;

    public ConsoleApp(FleetService fleet)
    {
        _fleet = fleet;
    }

    public void Run(string[] args)
    {
        if (args.Contains("--demo"))
        {
            RunDemo();
            return;
        }

        RunMenu();
    }

    private void RunMenu()
    {
        while (true)
        {
            Console.WriteLine();
            Console.WriteLine("VyshKat: ");
            Console.WriteLine("1. Add scooter");
            Console.WriteLine("2. Add bicycle");
            Console.WriteLine("3. Add electric bicycle");
            Console.WriteLine("4. Add helmet");
            Console.WriteLine("5. Add charging station");
            Console.WriteLine("6. Report");
            Console.WriteLine("7. Novice friendly items");
            Console.WriteLine("8. All numbers form inventory");
            Console.WriteLine("9. Demo");
            Console.WriteLine("0. Exit");
            Console.Write("Choose: ");

            var choice = Console.ReadLine();
            Console.WriteLine();

            switch (choice)
            {
                case "1":
                    AddScooter();
                    break;
                case "2":
                    AddBicycle();
                    break;
                case "3":
                    AddElectricBike();
                    break;
                case "4":
                    AddHelmet();
                    break;
                case "5":
                    AddChargingStation();
                    break;
                case "6":
                    PrintReport();
                    break;
                case "7":
                    PrintNoviceFriendly();
                    break;
                case "8":
                    PrintAllInventory();
                    break;
                case "9":
                    RunDemo();
                    break;
                case "0":
                    return;
                default:
                    Console.WriteLine("Unknown command.");
                    break;
            }
        }
    }

    private void AddScooter()
    {
        var transport = new Scooter(
            ReadString("Inventory number: "),
            ReadString("Name: "),
            ReadDouble("Daily energy consumption, kWh: "),
            ReadInt("Novice simplicity (1-10): "));

        AddTransport(transport);
    }

    private void AddBicycle()
    {
        var transport = new Bicycle(
            ReadString("Inventory number: "),
            ReadString("Name: "),
            ReadInt("Novice simplicity (1-10): "));

        AddTransport(transport);
    }

    private void AddElectricBike()
    {
        var transport = new ElectricBike(
            ReadString("Inventory number: "),
            ReadString("Name: "),
            ReadDouble("Daily energy consumption, kWh: "),
            ReadInt("Novice simplicity (1-10): "));

        AddTransport(transport);
    }

    private void AddHelmet()
    {
        var helmet = new Helmet(
            ReadString("Inventory number: "),
            ReadString("Name: "));

        _fleet.AddThing(helmet);
        Console.WriteLine($"Added: {helmet.Name} ({helmet.InventoryNumber})");
    }

    private void AddChargingStation()
    {
        var station = new ChargingStation(
            ReadString("Inventory number: "),
            ReadString("Name: "),
            ReadDouble("Daily energy consumption, kWh: "));

        _fleet.AddThing(station);
        Console.WriteLine($"Added: {station.Name} ({station.InventoryNumber})");
    }

    private void AddTransport(ITransport transport)
    {
        var result = _fleet.AddTransport(transport);

        Console.WriteLine(result.Accepted
            ? $"Accepted: {transport.Name} ({transport.InventoryNumber}). {result.Reason}"
            : $"Rejected: {transport.Name} ({transport.InventoryNumber}). {result.Reason}");
    }

    private void PrintReport()
    {
        Console.WriteLine($"Transports: {_fleet.TransportCount}");
        Console.WriteLine($"Things: {_fleet.ThingCount}");
        Console.WriteLine($"Total daily energy consumption: {_fleet.TotalDailyEnergyKwh:F2} kWh");
    }

    private void PrintNoviceFriendly()
    {
        var items = _fleet.GetTransportsForNovices().ToList();

        if (items.Count == 0)
        {
            Console.WriteLine("No novice-friendly transport available.");
            return;
        }

        Console.WriteLine("Novice-friendly transport:");
        foreach (var transport in items)
        {
            Console.WriteLine(
                $"{transport.InventoryNumber} | {transport.Name} | simplicity: {transport.NoviceSimplicity}");
        }
    }

    private void PrintAllInventory()
    {
        Console.WriteLine("All numbers form inventory");
        foreach (var item in _fleet.GetAllInventoryItems())
        {
            Console.WriteLine($"{item.InventoryNumber} | {item.Name}");
        }
    }

    private void RunDemo()
    {
        Console.WriteLine("Scenario demonstration");

        AddTransport(new Scooter("SCP-001", "City scooter", 1.2, 8));
        AddTransport(new ElectricBike("EB-002", "Electric bike", 2.4, 5));
        AddTransport(new Bicycle("BK-003", "City bicycle", 7));

        // Rejected
        AddTransport(new Scooter("SCP-BAD", "Overconsuming scooter", 7.5, 9));

        _fleet.AddThing(new Helmet("AOA-101", "City helmet"));
        _fleet.AddThing(new ChargingStation("CHG-201", "Charging station", 3.5));

        Console.WriteLine("Things added: AOA-101, CHG-201.");
        Console.WriteLine();

        PrintReport();
        Console.WriteLine();

        PrintNoviceFriendly();
        Console.WriteLine();

        PrintAllInventory();
    }

    private static string ReadString(string prompt)
    {
        while (true)
        {
            Console.Write(prompt);
            var value = Console.ReadLine();

            if (!string.IsNullOrWhiteSpace(value))
                return value.Trim();

            Console.WriteLine("The value cannot be empty");
        }
    }

    private static double ReadDouble(string prompt)
    {
        while (true)
        {
            Console.Write(prompt);
            var raw = Console.ReadLine()?.Replace(',', '.');

            if (double.TryParse(
                    raw,
                    NumberStyles.Float,
                    CultureInfo.InvariantCulture,
                    out var value) &&
                value >= 0)
            {
                return value;
            }

            Console.WriteLine("Enter positive number");
        }
    }

    private static int ReadInt(string prompt)
    {
        while (true)
        {
            Console.Write(prompt);

            if (int.TryParse(Console.ReadLine(), out var value) &&
                value is >= 1 and <= 10)
            {
                return value;
            }

            Console.WriteLine("Enter positive number from 1 to 10");
        }
    }
}