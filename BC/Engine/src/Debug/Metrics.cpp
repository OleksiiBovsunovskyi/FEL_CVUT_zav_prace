module Metrics;

Metrics& Metrics::get() {
    static Metrics instance;
    return instance;
}

void Metrics::endFrame() {
    last_    = current_;
    current_ = {};
}
