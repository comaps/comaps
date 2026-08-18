package app.organicmaps.transit.model;

import app.organicmaps.sdk.motis.model.Match;
import app.organicmaps.transit.vm.DeparturesUiState;

import java.util.List;

public record StopDepartureGroup(
    Match stop,
    List<DeparturesUiState.DepartureItem> departures
)
{}
