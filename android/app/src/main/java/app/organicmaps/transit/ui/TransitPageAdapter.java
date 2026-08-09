package app.organicmaps.transit.ui;

import android.annotation.SuppressLint;
import android.view.LayoutInflater;
import android.view.View;
import android.view.ViewGroup;

import androidx.annotation.NonNull;
import androidx.recyclerview.widget.RecyclerView;

import com.google.android.material.textview.MaterialTextView;

import app.organicmaps.R;
import app.organicmaps.sdk.motis.model.Match;

import java.util.ArrayList;
import java.util.List;
import java.util.Locale;

public class TransitPageAdapter extends RecyclerView.Adapter<TransitPageAdapter.VH>
{
  private final List<Match> items = new ArrayList<>();

  @NonNull
  private final Listener mListener;

  public TransitPageAdapter(@NonNull Listener listener) {this.mListener = listener;}

  @SuppressLint("NotifyDataSetChanged")
  public void submitList(List<Match> newItems)
  {
    items.clear();
    if (newItems != null) items.addAll(newItems);
    notifyDataSetChanged();
  }

  public interface Listener
  {
    void onStopClicked(@NonNull Match stop);

    void onRouteClicked(@NonNull Match stop);
  }

  static class VH extends RecyclerView.ViewHolder
  {
    final MaterialTextView nameTextView;
    final MaterialTextView subtitleTextView;
    final View routeButton;

    VH(@NonNull View itemView)
    {
      super(itemView);
      nameTextView = itemView.findViewById(R.id.tv__tp_name);
      subtitleTextView = itemView.findViewById(R.id.tv__tp_subtitle);
      routeButton = itemView.findViewById(R.id.btn__tp_route);
    }
  }

  @NonNull
  @Override
  public VH onCreateViewHolder(@NonNull ViewGroup parent, int viewType)
  {
    View v = LayoutInflater.from(parent.getContext())
        .inflate(R.layout.item_transit_stop, parent, false);
    return new VH(v);
  }

  @Override
  public void onBindViewHolder(@NonNull VH holder, int position)
  {
    Match stop = items.get(position);

    holder.nameTextView.setText(stop.getName());

    String subtitle = String.format(
        Locale.US,
        "Transit stop • %s • %.5f, %.5f",
        stop.getType(),
        stop.getLat().doubleValue(),
        stop.getLon().doubleValue()
    );

    holder.subtitleTextView.setText(subtitle);

    holder.itemView.setOnClickListener(v -> mListener.onStopClicked(stop));
    holder.routeButton.setOnClickListener(v -> mListener.onRouteClicked(stop));
  }

  @Override
  public int getItemCount()
  {
    return items.size();
  }
}
