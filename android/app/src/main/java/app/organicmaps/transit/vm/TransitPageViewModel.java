package app.organicmaps.transit.vm;

import androidx.lifecycle.LiveData;
import androidx.lifecycle.MutableLiveData;
import androidx.lifecycle.ViewModel;

import app.organicmaps.sdk.transit.TransitService;

public class TransitPageViewModel extends ViewModel
{
  private final TransitService repository;

  private final MutableLiveData<TransitPageUiState> uiState = new MutableLiveData<>(TransitPageUiState.initial());

  public TransitPageViewModel(TransitService repository)
  {
    this.repository = repository;
  }

  public LiveData<TransitPageUiState> getUiState()
  {
    return uiState;
  }

  public void onQueryChanged(String newQuery)
  {
    TransitPageUiState current = uiState.getValue();
    if (current == null) current = TransitPageUiState.initial();
    uiState.setValue(current.withQuery(newQuery));
  }

  public void onSearchClicked()
  {
    TransitPageUiState current = uiState.getValue();
    if (current == null) current = TransitPageUiState.initial();

    final String q = current.query;

    uiState.setValue(current.loading());

    // TODO(@NoelClick): Use current coordinates.
    repository.geocodeStops(q, 49.164427, -123.931597, null)
        .onSuccess(value -> {
          TransitPageUiState latest = uiState.getValue();
          if (latest == null) latest = TransitPageUiState.initial();
          uiState.setValue(latest.success(value));
        })
        .onFailure(error -> {
          TransitPageUiState latest = uiState.getValue();
          if (latest == null) latest = TransitPageUiState.initial();
          uiState.setValue(latest.error(error.getMessage() != null ? error.getMessage() : "Something went wrong"));
        });
  }
}
