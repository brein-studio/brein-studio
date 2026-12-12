"""Portable Xorshift64* sampler shared by standalone environment and policy."""
MASK64 = (1 << 64) - 1


class Random64:
    """Same Xorshift64* algorithm as the C executor."""
    def __init__(self, seed):
        self.seed(seed)

    def seed(self, seed):
        self.state = (int(seed) & MASK64) or 0x9e3779b97f4a7c15

    def next(self):
        z = self.state
        z ^= z >> 12
        z ^= (z << 25) & MASK64
        z ^= z >> 27
        self.state = z
        return (z * 2685821657736338717) & MASK64

    def uniform(self):
        return (self.next() >> 11) / 9007199254740992.0

    def index(self, n):
        if n <= 0:
            raise ValueError("Empty selection")
        threshold = (1 << 64) % n
        while True:
            x = self.next()
            if x >= threshold:
                return x % n

