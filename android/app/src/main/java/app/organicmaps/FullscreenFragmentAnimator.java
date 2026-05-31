package app.organicmaps;

import android.animation.Animator;
import android.animation.ValueAnimator;
import android.os.Bundle;
import android.view.View;
import android.view.animation.AccelerateInterpolator;

import androidx.annotation.IntegerRes;
import androidx.annotation.NonNull;
import androidx.annotation.Nullable;
import androidx.fragment.app.Fragment;

import app.organicmaps.util.UiUtils;

public class FullscreenFragmentAnimator
{
  private final MwmActivity mActivity;

  private final View mContainer;

  @IntegerRes
  private final int mDuration;

  FullscreenFragmentAnimator(@NonNull MwmActivity activity)
  {
    mActivity = activity;
    mContainer = mActivity.findViewById(R.id.fullscreen_fragment_container);
    mDuration = mActivity.getResources().getInteger(R.integer.anim_panel);
  }

  public void show(@NonNull Class<? extends Fragment> fragmentClass, @Nullable Bundle args, @Nullable Runnable completionListener)
  {
    if (isVisible())
    {
      Fragment currentFragment = mActivity.getSupportFragmentManager()
          .findFragmentById(R.id.fullscreen_fragment_container);

      if (currentFragment != null && currentFragment.getClass().equals(fragmentClass))
      {
        if (completionListener != null)
          completionListener.run();
        return;
      }

      hide(() -> show(fragmentClass, args, completionListener));
      return;
    }

    mActivity.replaceFullscreenFragmentInternal(fragmentClass, args);

    if (completionListener != null)
      completionListener.run();

    UiUtils.show(mContainer);

    int width = mContainer.getWidth();
    if (width == 0)
      width = mActivity.getResources().getDisplayMetrics().widthPixels;

    mContainer.setTranslationX(width);
    mContainer.setAlpha(0.0f);

    ValueAnimator animator = ValueAnimator.ofFloat(width, 0.0f);
    int finalWidth = width;
    animator.addUpdateListener(animation -> track((Float) animation.getAnimatedValue(), finalWidth));
    animator.setDuration(mDuration);
    animator.setInterpolator(new AccelerateInterpolator());
    animator.start();
  }

  public void hide(@Nullable Runnable completionListener)
  {
    if (!isVisible())
    {
      if (completionListener != null)
        completionListener.run();
      return;
    }

    int width = mContainer.getWidth();
    if (width == 0)
      width = mActivity.getResources().getDisplayMetrics().widthPixels;

    ValueAnimator animator = ValueAnimator.ofFloat(0.0f, width);
    int finalWidth = width;
    animator.addUpdateListener(animation -> track((Float) animation.getAnimatedValue(), finalWidth));
    animator.addListener(new UiUtils.SimpleAnimatorListener()
    {
      @Override
      public void onAnimationEnd(Animator animation)
      {
//        mActivity.clearFullscreenFragmentInternal();
        UiUtils.hide(mContainer);
        mContainer.setTranslationX(0.0f);
        mContainer.setAlpha(1.0f);

        if (completionListener != null)
          completionListener.run();
      }
    });

    animator.setDuration(mDuration);
    animator.setInterpolator(new AccelerateInterpolator());
    animator.start();
  }

  public boolean isVisible()
  {
    return UiUtils.isVisible(mContainer);
  }

  private void track(float offset, int width)
  {
    mContainer.setTranslationX(offset);

    float progress = 1.0f - Math.abs(offset / -width);
    mContainer.setAlpha(progress);
  }
}
