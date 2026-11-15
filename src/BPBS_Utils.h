#pragma once
#include <QObject>
#include <QString>
#include <QDateTime>
#include <vector>
#include <string>
#include <cstdint>
#include <utility>
#include <algorithm>
#include <stdexcept>
#include <limits>
namespace BPBS_Utils {
    class BigUInt {
    public:
        using Digit = std::uint32_t;
        using U64 = std::uint64_t;
        static constexpr U64 BASE = 1000000000ULL;
        BigUInt(U64 value = 0) {
            while (value > 0) {
                digits_.push_back(static_cast<Digit>(value % BASE));
                value /= BASE;
            }
        }
        bool isZero() const { return digits_.empty(); }
        int compare(const BigUInt& other) const {
            if (digits_.size() != other.digits_.size()) {
                return digits_.size() < other.digits_.size() ? -1 : 1;
            }
            for (std::size_t i = digits_.size(); i-- > 0;) {
                if (digits_[i] != other.digits_[i]) {
                    return digits_[i] < other.digits_[i] ? -1 : 1;
                }
            }
            return 0;
        }
        bool operator<(const BigUInt& o) const  { return compare(o) < 0; }
        bool operator<=(const BigUInt& o) const { return compare(o) <= 0; }
        bool operator>(const BigUInt& o) const  { return compare(o) > 0; }
        bool operator>=(const BigUInt& o) const { return compare(o) >= 0; }
        bool operator==(const BigUInt& o) const { return compare(o) == 0; }
        bool operator!=(const BigUInt& o) const { return compare(o) != 0; }
        BigUInt operator+(const BigUInt& other) const {
            BigUInt result;
            const std::size_t n = std::max(digits_.size(), other.digits_.size());
            result.digits_.resize(n, 0);
            U64 carry = 0;
            for (std::size_t i = 0; i < n; ++i) {
                U64 sum = carry;
                if (i < digits_.size()) sum += digits_[i];
                if (i < other.digits_.size()) sum += other.digits_[i];
                result.digits_[i] = static_cast<Digit>(sum % BASE);
                carry = sum / BASE;
            }
            if (carry != 0) result.digits_.push_back(static_cast<Digit>(carry));
            result.normalize();
            return result;
        }
        BigUInt& operator++() {
            addSmall(1);
            return *this;
        }
        BigUInt operator-(const BigUInt& other) const {
            if (*this < other) throw std::underflow_error("BigUInt subtraction underflow");
            BigUInt result;
            result.digits_ = digits_;
            std::int64_t borrow = 0;
            for (std::size_t i = 0; i < result.digits_.size(); ++i) {
                std::int64_t value = static_cast<std::int64_t>(result.digits_[i]) - borrow;
                if (i < other.digits_.size()) value -= other.digits_[i];
                if (value < 0) {
                    value += static_cast<std::int64_t>(BASE);
                    borrow = 1;
                } else {
                    borrow = 0;
                }
                result.digits_[i] = static_cast<Digit>(value);
            }
            result.normalize();
            return result;
        }
        BigUInt operator*(const BigUInt& other) const {
            BigUInt result;
            if (isZero() || other.isZero()) return result;
            result.digits_.assign(digits_.size() + other.digits_.size() + 1, 0);
            for (std::size_t i = 0; i < digits_.size(); ++i) {
                U64 carry = 0;
                for (std::size_t j = 0; j < other.digits_.size(); ++j) {
                    const U64 cur = static_cast<U64>(result.digits_[i + j]) +
                                    static_cast<U64>(digits_[i]) * other.digits_[j] + carry;
                    result.digits_[i + j] = static_cast<Digit>(cur % BASE);
                    carry = cur / BASE;
                }
                std::size_t pos = i + other.digits_.size();
                while (carry != 0) {
                    const U64 cur = static_cast<U64>(result.digits_[pos]) + carry;
                    result.digits_[pos] = static_cast<Digit>(cur % BASE);
                    carry = cur / BASE;
                    ++pos;
                }
            }
            result.normalize();
            return result;
        }
        static std::pair<BigUInt, BigUInt> divmod(const BigUInt& dividend, const BigUInt& divisor) {
            if (divisor.isZero()) throw std::domain_error("BigUInt division by zero");
            BigUInt quotient, remainder;
            if (dividend < divisor) return {quotient, dividend};
            quotient.digits_.assign(dividend.digits_.size(), 0);
            for (std::size_t i = dividend.digits_.size(); i-- > 0;) {
                remainder.shiftBaseAdd(dividend.digits_[i]);
                std::int64_t low = 0, high = static_cast<std::int64_t>(BASE - 1);
                Digit best = 0;
                while (low <= high) {
                    const Digit mid = static_cast<Digit>(low + (high - low) / 2);
                    const BigUInt product = divisor.multiplySmall(mid);
                    if (product <= remainder) {
                        best = mid;
                        low = static_cast<std::int64_t>(mid) + 1;
                    } else {
                        high = static_cast<std::int64_t>(mid) - 1;
                    }
                }
                quotient.digits_[i] = best;
                if (best != 0) remainder = remainder - divisor.multiplySmall(best);
            }
            quotient.normalize();
            remainder.normalize();
            return {quotient, remainder};
        }
        std::string toString() const {
            if (isZero()) return "0";
            std::string result = std::to_string(digits_.back());
            for (std::size_t i = digits_.size() - 1; i-- > 0;) {
                std::string part = std::to_string(digits_[i]);
                result.append(9 - part.size(), '0');
                result += part;
            }
            return result;
        }
        U64 toUint64() const {
            U64 result = 0;
            for (std::size_t i = digits_.size(); i-- > 0;) {
                result = result * BASE + digits_[i];
            }
            return result;
        }
    private:
        std::vector<Digit> digits_;
        void normalize() {
            while (!digits_.empty() && digits_.back() == 0) digits_.pop_back();
        }
        void addSmall(Digit value) {
            U64 carry = value;
            std::size_t i = 0;
            while (carry != 0) {
                if (i == digits_.size()) digits_.push_back(0);
                const U64 sum = static_cast<U64>(digits_[i]) + carry;
                digits_[i] = static_cast<Digit>(sum % BASE);
                carry = sum / BASE;
                ++i;
            }
        }
        BigUInt multiplySmall(Digit value) const {
            BigUInt result;
            if (value == 0 || isZero()) return result;
            result.digits_.resize(digits_.size(), 0);
            U64 carry = 0;
            for (std::size_t i = 0; i < digits_.size(); ++i) {
                const U64 cur = static_cast<U64>(digits_[i]) * value + carry;
                result.digits_[i] = static_cast<Digit>(cur % BASE);
                carry = cur / BASE;
            }
            if (carry != 0) result.digits_.push_back(static_cast<Digit>(carry));
            result.normalize();
            return result;
        }
        void shiftBaseAdd(Digit digit) {
            digits_.insert(digits_.begin(), digit);
            normalize();
        }
    };
    struct PreciseBitRateResult {
        bool success = false;
        qint64 bitRateBps = 0;
        QString bitRateKbpsText;
        QString errorMessage;
    };
    inline PreciseBitRateResult calculatePreciseBitRate(qint64 audioBytes, int64_t totalSamples, int sampleRate) {
        PreciseBitRateResult res;
        if (audioBytes <= 0 || totalSamples <= 0 || sampleRate <= 0) return res;
        using U64 = std::uint64_t;
        try {
            const BigUInt bytes(static_cast<U64>(audioBytes));
            const BigUInt samples(static_cast<U64>(totalSamples));
            const BigUInt sr(static_cast<U64>(sampleRate));
            const BigUInt numerator = bytes * BigUInt(8) * sr;
            auto [quotient, remainder] = BigUInt::divmod(numerator, samples);
            if (remainder * BigUInt(2) >= samples) ++quotient;
            const BigUInt maxBitRate(static_cast<U64>(std::numeric_limits<qint64>::max()));
            if (quotient > maxBitRate) {
                res.errorMessage = QStringLiteral("Out qint64");
                return res;
            }
            res.bitRateBps = static_cast<qint64>(quotient.toUint64());
            const BigUInt scaledNumerator = numerator * BigUInt(1000000);
            auto [displayValue, displayRemainder] = BigUInt::divmod(scaledNumerator, samples);
            if (displayRemainder * BigUInt(2) >= samples) ++displayValue;
            const BigUInt billion(1000000000);
            auto [integerPart, fractionalPart] = BigUInt::divmod(displayValue, billion);
            std::string fraction = fractionalPart.toString();
            if (fraction.size() < 9) fraction.insert(0, 9 - fraction.size(), '0');
            res.bitRateKbpsText = QString::fromStdString(integerPart.toString()) + QStringLiteral(".") + QString::fromStdString(fraction);
            res.success = true;
        } catch (const std::exception& e) {
            res.errorMessage = QString::fromLocal8Bit(e.what());
        }
        return res;
    }
    inline QString formatSamplesDuration(int64_t totalSamples, int sampleRate) {
        if (sampleRate <= 0 || totalSamples < 0) return QStringLiteral("00:00.000000000");
        int64_t secInt = totalSamples / sampleRate;
        int64_t remSamples = totalSamples % sampleRate;
        uint64_t nanoSec = (static_cast<uint64_t>(remSamples) * 1000000000ULL + (sampleRate / 2)) / sampleRate;
        if (nanoSec >= 1000000000ULL) {
            nanoSec -= 1000000000ULL;
            secInt += 1;
        }
        int hours = static_cast<int>(secInt / 3600);
        int minutes = static_cast<int>((secInt % 3600) / 60);
        int seconds = static_cast<int>(secInt % 60);
        QString durationStr = (hours > 0)
            ? QString("%1:%2:%3").arg(hours, 2, 10, QChar('0')).arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'))
            : QString("%1:%2").arg(minutes, 2, 10, QChar('0')).arg(seconds, 2, 10, QChar('0'));
        durationStr += QString(".%1").arg(nanoSec, 9, 10, QChar('0'));
        return durationStr;
    }
    inline QString getCurrentTimestamp() {
        return QDateTime::currentDateTime().toString("[yyyyMMdd hh:mm:ss.zzz]");
    }
    inline QString formatDuration(double seconds) {
        if (seconds < 0) return "00:00";
        int totalSec = static_cast<int>(seconds);
        int h = totalSec / 3600;
        int m = (totalSec % 3600) / 60;
        int s = totalSec % 60;
        if (h > 0) {
            return QString("%1:%2:%3")
                .arg(h, 2, 10, QChar('0'))
                .arg(m, 2, 10, QChar('0'))
                .arg(s, 2, 10, QChar('0'));
        }
        return QString("%1:%2")
            .arg(m, 2, 10, QChar('0'))
            .arg(s, 2, 10, QChar('0'));
    }
    inline QString formatPreciseDuration(double total_seconds) {
        if (total_seconds < 0) return "00:00.000";
        long long total_milliseconds = static_cast<long long>(total_seconds * 1000.0);
        long long milliseconds = total_milliseconds % 1000;
        long long total_secs = total_milliseconds / 1000;
        long long seconds = total_secs % 60;
        long long total_mins = total_secs / 60;
        long long minutes = total_mins % 60;
        long long hours = total_mins / 60;
        if (hours > 0) {
            return QString("%1:%2:%3.%4")
                .arg(hours)
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        } else {
            return QString("%1:%2.%3")
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        }
    }
    inline QString formatPreciseDuration(long long microseconds) {
        if (microseconds <= 0) return "00:00.000";
        long long total_milliseconds = microseconds / 1000;
        int milliseconds = total_milliseconds % 1000;
        long long total_secs = total_milliseconds / 1000;
        int seconds = total_secs % 60;
        long long total_mins = total_secs / 60;
        int minutes = total_mins % 60;
        long long hours = total_mins / 60;
        if (hours > 0) {
            return QString("%1:%2:%3.%4")
                .arg(hours)
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        } else {
            return QString("%1:%2.%3")
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        }
    }
    inline QString formatElapsedTime(qint64 ms) {
        if (ms < 0) return "00:00.000";
        qint64 milliseconds = ms % 1000;
        qint64 total_seconds = ms / 1000;
        qint64 seconds = total_seconds % 60;
        qint64 total_minutes = total_seconds / 60;
        qint64 minutes = total_minutes % 60;
        qint64 hours = total_minutes / 60;
        if (hours > 0) {
            return QString("%1:%2:%3.%4")
                .arg(hours)
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        } else {
            return QString("%1:%2.%3")
                .arg(minutes, 2, 10, QChar('0'))
                .arg(seconds, 2, 10, QChar('0'))
                .arg(milliseconds, 3, 10, QChar('0'));
        }
    }
}