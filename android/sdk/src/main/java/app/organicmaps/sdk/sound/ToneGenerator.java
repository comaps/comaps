package app.organicmaps.sdk.sound;

/**
 * https://github.com/stefanhaustein/android-tone-generator/blob/33bb972771e42b0f4f629ffdff53561d53be812a/core/src/main/java/org/kobjects/atg/ToneGenerator.java
 * Apache 2.0 (c) Stefan Haustein
 * Modified to pass lint and to support changing parameters during playback
 */

import android.media.AudioAttributes;
import android.media.AudioFormat;
import android.media.AudioManager;
import android.media.AudioTrack;
import android.media.VolumeShaper;
import android.os.Build;

import androidx.annotation.NonNull;

/**
 * The generator is a lightweight object for configuring tones, similar to a builder.
 * While it's thread safe, it probably shouldn't be shared across threads unless the tone
 * configuration is identical.
 */
public class ToneGenerator {
  public static final int SAMPLE_RATE = 44100;
  public static final int MIN_FREQUENCY = SAMPLE_RATE / 360;
  public static final int MAX_FREQUENCY = SAMPLE_RATE / 3;

  public static final WaveFunction SAWTOOTH = x -> 2*x-1;
  public static final WaveFunction SINE = x -> (float) Math.sin(2 * Math.PI * x);
  public static final WaveFunction TRIANGLE = x -> x < 0.5 ? 4*x - 2 : (3 - 4*x);
  public static final WaveFunction PULSE = x -> x < 0.5 ? -1 : 1;

  private static final AudioAttributes AUDIO_ATTRIBUTES = new AudioAttributes.Builder()
      .setUsage(AudioAttributes.USAGE_GAME).build();

  private static final AudioFormat AUDIO_FORMAT = new AudioFormat.Builder()
      .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
      .setSampleRate(SAMPLE_RATE)
      .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
      .build();

  private static final int ENVELOPE_STEPS = 100;

  private static final long MS_TO_NS = 1000000;

  private static float clamp(float value, float min, float max) {
    return value < min ? min : value > max ? max : value;
  }

  private static float fade(float from, float to, float progress) {
    progress = clamp(progress, 0, 1);
    return from * (1 - progress) + to * progress;
  }

  private float attackReleaseTimeMs = 10;

  private WaveFunction waveForm = SINE;

  private Tone tone;

  public void setAttackReleaseTimeMs(float value) {
    if (tone != null)
      throw new IllegalStateException("Attack cannot be changed once started");
    attackReleaseTimeMs = value;
  }


  public void setWaveForm(WaveFunction fn) {
    if (tone != null)
      throw new IllegalStateException("Waveform cannot be changed once started");
    this.waveForm = fn;
  }

  public synchronized void start(float frequency, float volume) {
    if (tone == null)
    {
      tone = new Tone(frequency, volume);
      tone.play();
    }
    else
    {
      Tone oldTone = tone;
      tone = new Tone(oldTone.audioTrack.getAudioSessionId(), frequency, volume);
      oldTone.end();
      tone.play();
    }
  }

  public synchronized void stop()
  {
    if (tone != null)
    {
      tone.end();
      tone = null;
    }
  }

  public class Tone {
    private final float frequency;
    private final float volume;
    private final float attackReleaseTimeNs = Math.max(1, MS_TO_NS * attackReleaseTimeMs);

    private AudioTrack audioTrack;
    private boolean endRequested;
    private boolean started;
    private int sessionID = AudioManager.AUDIO_SESSION_ID_GENERATE;

    Tone(float frequency, float volume) {
      if (frequency < MIN_FREQUENCY || frequency > MAX_FREQUENCY) {
        throw new IllegalArgumentException("frequency " + frequency + " out of range (" + MIN_FREQUENCY + ".." + MAX_FREQUENCY + ")");
      }
      if (volume < 0 || volume > 1)
        throw new IllegalArgumentException("volume " + volume + " out of range");
      this.frequency = frequency;
      this.volume = volume;
    }

    Tone(int sessionID, float frequency, float volume) {
      this(frequency, volume);
      this.sessionID = sessionID;
    }

    private void waitNs(float ns) throws InterruptedException {
      // TODO handle spurious wakeup?
      long l = Math.max(MS_TO_NS / 10, (long) ns);
      wait(l / MS_TO_NS, (int) (l % MS_TO_NS));
    }

    synchronized void play() {
      if (started) {
        throw new IllegalStateException("Tone already playing.");
      }
      started = true;
          int minBufferSize = AudioTrack.getMinBufferSize(SAMPLE_RATE, AudioFormat.CHANNEL_OUT_MONO, AudioFormat.ENCODING_PCM_16BIT);

          // Implicitly doubling
          int minSampleCount = minBufferSize;

          WaveFunction waveForm = ToneGenerator.this.waveForm;
          int period;
          int count;
          short[] waveBuffer;

          period = Math.round((float) SAMPLE_RATE / MIN_FREQUENCY);
          count = (minSampleCount + period) / period;
          waveBuffer = new short[period * count];
          for (int i = 0; i < period; i++) {
            waveBuffer[i] = (short) (clamp(Math.round(Short.MAX_VALUE * waveForm.apply(i / (period - 1f))), Short.MIN_VALUE, Short.MAX_VALUE));
          }
          for (int i = 0; i < count; i++) {
            System.arraycopy(waveBuffer, 0, waveBuffer, i * period, period);
          }

          audioTrack = new AudioTrack(AUDIO_ATTRIBUTES,
              AUDIO_FORMAT, 2 * period * count,
              AudioTrack.MODE_STATIC, sessionID);

          audioTrack.setPlaybackRate(Math.round(frequency * (float)SAMPLE_RATE / MIN_FREQUENCY));

          audioTrack.write(waveBuffer, 0, count * period);
          audioTrack.setLoopPoints(0, period * count, -1);

      new Thread(() -> {
        synchronized (Tone.this) {

          try
          {

            // XXX behaviour is not identical across versions!
            // For example in pre-O, playback cannot be cancelled until attack complete,
            // in O+, ending playback immediately starts symmetric release curve.
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O)
            {
              VolumeShaper.Configuration shape = new VolumeShaper.Configuration.Builder()
                  .setInterpolatorType(VolumeShaper.Configuration.INTERPOLATOR_TYPE_LINEAR)
                  .setCurve(new float[] { 0.f, 1.f }, // times
                      new float[] { 0.f, volume }) // volumes
                  .setDuration(Math.round(attackReleaseTimeMs))
                  .build();
              try (VolumeShaper shaper = audioTrack.createVolumeShaper(shape))
              {
                shaper.apply(VolumeShaper.Operation.PLAY);
                audioTrack.play();
                if (!endRequested)
                  Tone.this.wait();

                shaper.apply(VolumeShaper.Operation.REVERSE);
              }
            }
            else
            {
              audioTrack.setVolume(0);
              long startTimeNs = System.nanoTime();

              audioTrack.play();
              // Attack
              float currentVolume;
              long dt;
              do
              {
                waitNs(attackReleaseTimeNs / ENVELOPE_STEPS);
                dt = System.nanoTime() - startTimeNs;
                currentVolume = fade(0, volume, dt / attackReleaseTimeNs);
                audioTrack.setVolume(currentVolume);
              } while (dt < attackReleaseTimeNs);

              if (currentVolume > 0)
              {
                // Sustain
                if (!endRequested)
                {
                  Tone.this.wait();
                }
              }

              // Release
              long endTimeNs = System.nanoTime();
              do
              {
                waitNs(attackReleaseTimeNs / ENVELOPE_STEPS);
                dt = System.nanoTime() - endTimeNs;
                audioTrack.setVolume(fade(currentVolume, 0, dt / attackReleaseTimeNs));
              } while (dt < attackReleaseTimeNs);
            }
            audioTrack.stop();
          } catch (InterruptedException e) {
            audioTrack.stop();
          } finally {
            audioTrack.release();
          }
        }
      }).start();
    }

    public synchronized void end() {
      endRequested = true;
      notify();
    }
  }

  public interface WaveFunction {
    /**
     * Input will range from 0..1; output is expected in the range from -1 to 1.
     */
    float apply(float in);
  }
}
