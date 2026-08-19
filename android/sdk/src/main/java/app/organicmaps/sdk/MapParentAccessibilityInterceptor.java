package app.organicmaps.sdk;

import android.content.Context;
import android.util.AttributeSet;
import android.view.accessibility.AccessibilityEvent;
import android.view.View;
import android.widget.FrameLayout;
import androidx.annotation.NonNull;

import app.organicmaps.sdk.MapView;

/**
  * An unfortunate hack, because ExploreByTouchHelper provides no mechanism to monitor focus changes.
  */
public class MapParentAccessibilityInterceptor extends FrameLayout
{
  public MapParentAccessibilityInterceptor(Context context)
  {
    super(context);
  }

  public MapParentAccessibilityInterceptor(Context context, AttributeSet attrs)
  {
    super(context, attrs);
  }

  public MapParentAccessibilityInterceptor(Context context, AttributeSet attrs, int defStyleAttr)
  {
    super(context, attrs, defStyleAttr);
  }

  public MapParentAccessibilityInterceptor(Context context, AttributeSet attrs, int defStyleAttr, int defStyleRes)
  {
    super(context, attrs, defStyleAttr, defStyleRes);
  }

  @Override
  public boolean onRequestSendAccessibilityEvent(@NonNull View child, @NonNull AccessibilityEvent event)
  {
    ((MapView) child).onParentAccessibilityEvent(event);
    return super.onRequestSendAccessibilityEvent(child, event);
  }
}
