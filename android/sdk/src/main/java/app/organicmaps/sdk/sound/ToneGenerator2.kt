package app.organicmaps.sdk.sound

import android.media.AudioAttributes
import android.media.AudioFormat
import android.media.AudioManager
import android.media.AudioTrack
import android.os.Build
import androidx.annotation.RequiresApi
import app.organicmaps.sdk.BuildConfig
import java.util.concurrent.LinkedBlockingQueue
import kotlin.concurrent.thread
import kotlin.math.roundToInt
import kotlin.math.sin

/**
 * Thread safe as long as external synchronization is used.
 */
// Crashes without https://android.googlesource.com/platform/frameworks/av/+/48e98cf8dbd9fa212a0e129822929dc40e6c3898
@RequiresApi(Build.VERSION_CODES.R)
class ToneGenerator2 : AutoCloseable {
    private enum class State {
        New,
        Attack,
        Sustain,
        Release,
        Stopped,
    }

    private sealed interface Message {
        data class StartWithPeriod(val newPeriod: Int) : Message
        object StopPlayback : Message
        object Shutdown : Message
    }
    private val messageQueue = LinkedBlockingQueue<Message>()

    private val attackFrames: Int
    private var sustainLevel: Float
    private var periodFrames: Int? = null
    private val releaseFrames: Int

    private var currentFrameInPeriod: Int = 0
    private var currentFrameInState: Int = 0

    constructor(attackTime: Float, sustainLevel: Float, releaseTime: Float) {
        this.attackFrames = (attackTime * SAMPLE_RATE).roundToInt()
        this.sustainLevel = sustainLevel
        this.releaseFrames = (releaseTime * SAMPLE_RATE).roundToInt()
    }

    private var state: State = State.New
    private var buffer: ShortArray? = null

    private var threadStarted = false
    private var awaitingShutdown = false
    private var shutdownRequested = false

    private val SAMPLE_RATE = 44100

    private val AUDIO_ATTRIBUTES = AudioAttributes.Builder()
        .setUsage(AudioAttributes.USAGE_GAME).build()

    private val AUDIO_FORMAT = AudioFormat.Builder()
        .setEncoding(AudioFormat.ENCODING_PCM_16BIT)
        .setSampleRate(SAMPLE_RATE)
        .setChannelMask(AudioFormat.CHANNEL_OUT_MONO)
        .build()

    private val track: AudioTrack = AudioTrack(AUDIO_ATTRIBUTES, AUDIO_FORMAT, 2, AudioTrack.MODE_STREAM, AudioManager.AUDIO_SESSION_ID_GENERATE)

    /**
     * Request that the tone generator starts playing a tone
     */
    fun play(frequency: Int) {
        check (!shutdownRequested) { "Cannot start playing after shutdown requested" }
        messageQueue.put(Message.StartWithPeriod(SAMPLE_RATE / frequency))
        if (!threadStarted) {
            thread {
                refill()
            }
        }
    }

    /**
     * Request that the tone generator becomes silent. Does not free any resources.
     */
    fun stop() {
        messageQueue.put(Message.StopPlayback)
    }

    /**
     * Request that the tone generator stops playing and frees all resources.
     */
    override fun close() {
        shutdownRequested = true
        stop()
        messageQueue.put(Message.Shutdown)
    }

    private fun refill() {
        outer@do {
            when (state) {
                State.New -> {
                    waitParamsChanged()
                    track.play()
                }
                State.Attack, State.Release -> {
                    val nextTransition = if (state == State.Attack) attackFrames else releaseFrames
                    val nextState = if (state == State.Attack) State.Sustain else State.Stopped
                    do {
                        computeAndWrite(nextTransition - currentFrameInState)
                    } while (nextTransition > currentFrameInState)
                    state = nextState
                    currentFrameInState = 0
                }
                State.Sustain -> {
                    val periodFrames = periodFrames!!
                    while (currentFrameInPeriod != 0) {
                        computeAndWrite(periodFrames - currentFrameInPeriod)
                    }
                    pollParamsChanged()
                    computeAndWrite(periodFrames)
                    while (currentFrameInPeriod == 0 && !pollParamsChanged()) {
                        write(buffer!!, 0, periodFrames)
                    }
                }
                State.Stopped -> {
                    track.pause()
                    if (awaitingShutdown) {
                        track.stop()
                        return
                    }
                    waitParamsChanged()
                }
            }
        } while (true)
    }

    private fun getValue(frameInPeriod: Int, frameInState: Int): Short {
        val y = (Short.MAX_VALUE * sin(frameInPeriod.toDouble() / periodFrames!!)).roundToInt().toShort()
        val shape = when (state) {
            State.New, State.Stopped -> error("Can't call getValue in state $state")
            State.Attack -> frameInState.toDouble() / attackFrames
            State.Sustain -> 1.toDouble()
            State.Release -> 1 - (frameInState.toDouble() / releaseFrames)
        }
        return (y * shape).roundToInt().toShort()
    }

    private fun computeAndWrite(count: Int) {
        if (buffer == null || buffer!!.size < count) {
            buffer = ShortArray(count)
        }
        val buffer = buffer!!
        for (i in 0 until count) {
            buffer[i] = getValue((currentFrameInPeriod + i) % periodFrames!!, currentFrameInState + i)
        }
        write(buffer, 0, count)
    }

    private fun write(buffer: ShortArray, offset: Int, count: Int) {
        val written = track.write(buffer, offset, count)
        currentFrameInState += written
        currentFrameInPeriod = (currentFrameInPeriod + written) % periodFrames!!
    }

    private fun pollParamsChanged(): Boolean {
        // check for change, and correct currentFrameInPeriod if so
        messageQueue.poll()?.let {
            paramsChanged(it)
            return true
        }
        return false
    }

    private fun waitParamsChanged() {
        paramsChanged(messageQueue.take())
    }

    private fun paramsChanged(message: Message) {
        if (BuildConfig.DEBUG && currentFrameInPeriod != 0)
            throw AssertionError("Can't update params in the middle of a wave")
        when (message) {
            is Message.StartWithPeriod -> {
                val (newState, newFrameInState) = when (state) {
                    State.New, State.Stopped -> Pair(State.Attack, 0)
                    State.Attack -> Pair(State.Attack, currentFrameInState)
                    State.Sustain -> Pair(State.Sustain, currentFrameInState)
                    State.Release -> Pair(State.Attack, (attackFrames * (1 - (currentFrameInState.toDouble() / releaseFrames))).roundToInt())
                }

                currentFrameInPeriod = if (state == State.New || state == State.Stopped || currentFrameInPeriod == 0 /* should always be true */)
                    0
                else
                    (message.newPeriod * (currentFrameInPeriod.toDouble() / periodFrames!!)).roundToInt()
                state = newState
                currentFrameInState = newFrameInState
                periodFrames = message.newPeriod
            }

            Message.StopPlayback -> {
                val (newState, newFrameInState) = when (state) {
                    State.New, State.Stopped -> state to 0
                    State.Attack -> Pair(State.Release, (releaseFrames * (1 - (currentFrameInState.toDouble() / attackFrames))).roundToInt())
                    State.Sustain -> Pair(State.Release, 0)
                    State.Release -> Pair(State.Release, currentFrameInState)
                }
                if (state == State.New || state == State.Stopped)
                    currentFrameInPeriod = 0
                state = newState
                currentFrameInState = newFrameInState
            }

            Message.Shutdown -> {
                awaitingShutdown = true
            }
        }
    }
}
