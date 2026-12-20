"""Offline PCM16 low-pass resampling for bounded AICA effect buffers."""
import math

def resample(samples, source_rate, target_rate):
    assert samples and 0 < target_rate <= source_rate
    if source_rate == target_rate:
        return list(samples)
    count = round(len(samples) * target_rate / source_rate)
    cutoff = .45 * target_rate / source_rate
    radius = 24
    output = []
    for i in range(count):
        position = i * source_rate / target_rate
        center = math.floor(position)
        value = weight_sum = 0.
        for j in range(center-radius+1, center+radius+1):
            distance = j-position
            sinc = 2*cutoff if not distance else math.sin(2*math.pi*cutoff*distance)/(math.pi*distance)
            window = .5 + .5*math.cos(math.pi*distance/radius)
            weight = sinc*window
            value += samples[min(len(samples)-1, max(0, j))]*weight
            weight_sum += weight
        output.append(max(-32768, min(32767, round(value/weight_sum))))
    return output
