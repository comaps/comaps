package app.organicmaps.transit.vm;

import androidx.annotation.NonNull;
import androidx.lifecycle.ViewModel;
import androidx.lifecycle.ViewModelProvider;

import app.organicmaps.sdk.transit.TransitService;

public class TransitPageViewModelFactory implements ViewModelProvider.Factory
{
  private final TransitService repository;

  public TransitPageViewModelFactory(TransitService repository)
  {
    this.repository = repository;
  }

  @NonNull
  @Override
  @SuppressWarnings("unchecked")
  public <T extends ViewModel> T create(@NonNull Class<T> modelClass)
  {
    if (modelClass.isAssignableFrom(TransitPageViewModel.class))
    {
      return (T) new TransitPageViewModel(repository);
    }
    throw new IllegalArgumentException("Unknown ViewModel class");
  }
}
