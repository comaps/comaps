package app.organicmaps.sdk.transit;

import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.sdk.motis.model.Stoptimes200Response;

public record StopDepartures(
    Match stop,
    Stoptimes200Response departures)
{}
