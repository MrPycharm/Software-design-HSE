namespace VyshKat.Domain;

public sealed record InspectionResult(bool Accepted, string Reason)
{
    public static InspectionResult Accept(string reason = "Inspection passed")
        => new(true, reason);

    public static InspectionResult Reject(string reason)
        => new(false, reason);
}

public interface IServiceCenter
{
    InspectionResult Inspect(ITransport transport);
}