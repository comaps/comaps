package app.organicmaps.sdk.util.concurrency;

import androidx.core.util.Function;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.concurrent.Executor;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;

public class AsyncResult<T> {

  public interface SuccessHandler<T> {
    void handle(T value);
  }

  public interface FailureHandler {
    void handle(Throwable error);
  }

  private final Executor executor;

  private SuccessHandler<T> successHandler;
  private FailureHandler failureHandler;

  private boolean completed = false;
  private T value;
  private Throwable error;

  public AsyncResult(Executor executor) {
    this.executor = executor;
  }

  public void complete(T value) {
    this.completed = true;
    this.value = value;
    dispatch();
  }

  public void fail(Throwable error) {
    this.completed = true;
    this.error = error;
    dispatch();
  }

  private void dispatch() {
    executor.execute(() -> {
      if (error != null && failureHandler != null) {
        failureHandler.handle(error);
      } else if (value != null && successHandler != null) {
        successHandler.handle(value);
      }
    });
  }

  public AsyncResult<T> onSuccess(SuccessHandler<T> handler) {
    this.successHandler = handler;
    if (completed && error == null) dispatch();
    return this;
  }

  public AsyncResult<T> onFailure(FailureHandler handler) {
    this.failureHandler = handler;
    if (completed && error != null) dispatch();
    return this;
  }

  public <R> AsyncResult<R> thenApply(Function<T, R> mapper) {
    AsyncResult<R> next = new AsyncResult<>(executor);

    onSuccess(value -> {
      try {
        next.complete(mapper.apply(value));
      } catch (Throwable t) {
        next.fail(t);
      }
    });

    onFailure(next::fail);
    return next;
  }

  public <R> AsyncResult<R> thenCompose(Function<T, AsyncResult<R>> mapper) {
    AsyncResult<R> next = new AsyncResult<>(executor);

    onSuccess(value -> {
      try {
        mapper.apply(value)
            .onSuccess(next::complete)
            .onFailure(next::fail);
      } catch (Throwable t) {
        next.fail(t);
      }
    });

    onFailure(next::fail);
    return next;
  }

  public static <T> AsyncResult<List<T>> all(
      Executor executor,
      List<AsyncResult<T>> resultList
  )
  {
    AsyncResult<List<T>> combined = new AsyncResult<>(executor);

    if (resultList.isEmpty())
    {
      combined.complete(Collections.emptyList());
      return combined;
    }

    List<T> values = new ArrayList<>(Collections.nCopies(resultList.size(), null));
    AtomicInteger remaining = new AtomicInteger(resultList.size());
    AtomicBoolean failed = new AtomicBoolean(false);

    for (int i = 0; i < resultList.size(); i++)
    {
      int index = i;

      resultList.get(i)
          .onSuccess(value -> {
            if (failed.get())
              return;

            values.set(index, value);

            if (remaining.decrementAndGet() == 0)
              combined.complete(values);
          })
          .onFailure(error -> {
            if (failed.compareAndSet(false, true))
              combined.fail(error);
          });
    }

    return combined;
  }
}

