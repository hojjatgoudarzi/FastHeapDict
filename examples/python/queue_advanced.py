# Author = Hojjat T. Goudarzi

from fastheapdict import DenseFastHeapDict

# Event timestamps in integer nanoseconds; avoid float rounding above 2**53.
epoch = 2**60
n_devices = 8
events = DenseFastHeapDict(n_devices, priority_type="int", capacity=n_devices)
delays = [17, 9, 23, 15, 28, 19, 31, 25]
periods = [10, 11, 14, 12, 13, 18, 16, 20]

for device, delay in enumerate(delays):
    events.insert(device, epoch + delay)

events.decrease_key(3, epoch + 4)  # Earlier wake-up.
events.increase_key(1, epoch + 12)
events.erase(6)                     # Cancel device 6.

deadline = epoch + 45
processed = []
while events and events.peek()[1] <= deadline:
    device, timestamp = events.pop()
    processed.append((device, timestamp - epoch))

    # Reinsert the same ID with its next deadline.
    next_time = timestamp + periods[device]
    if next_time <= deadline:
        events.insert(device, next_time)

assert processed[0] == (3, 4)
assert all(a[1] <= b[1] for a, b in zip(processed, processed[1:]))
assert all(device != 6 for device, _ in processed)
assert events.check_invariants()
events.clear_and_release()
assert len(events) == 0
print("Processed events:", processed)
