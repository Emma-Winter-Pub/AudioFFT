#include "BPBS_Decoder.h"
#include "BPBS_Utils.h"
#include "AlignedAllocator.h"
#include "TextEncodingHelper.h"
extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libswresample/swresample.h>
#include <libavutil/opt.h>
#include <libavutil/intreadwrite.h>
}
#include <algorithm>
#include <cmath>
#include <QFileInfo>
static int read_packet_from_stream(void* opaque, uint8_t* buf, int buf_size) {
    BPBS_Buffer* sb = static_cast<BPBS_Buffer*>(opaque);
    if (!sb) return AVERROR_EOF;
    int bytesRead = sb->read(buf, buf_size);
    if (bytesRead < 0) {
        return AVERROR(EIO);
    }
    if (bytesRead == 0) {
        return AVERROR_EOF;
    }
    return bytesRead;
}
static int64_t io_seek_packet(void *opaque, int64_t offset, int whence) {
    BPBS_Buffer* sb = static_cast<BPBS_Buffer*>(opaque);
    if (!sb) return -1;
    return sb->seekRequest(offset, whence);
}
BPBS_Decoder::BPBS_Decoder() {}
BPBS_Decoder::~BPBS_Decoder() {
    close();
}
void BPBS_Decoder::close() {
    m_swrCtx.reset();
    m_codecCtx.reset();
    m_formatCtx.reset();
    m_frame.reset();
    m_packet.reset();
    if (m_avioCtx) {
        if (m_avioCtx->buffer) {
            av_freep(&m_avioCtx->buffer);
        }
        avio_context_free(&m_avioCtx);
        m_avioCtx = nullptr;
    }
    m_avioBuffer = nullptr;
    m_holdback32.clear();
    m_truePcm32.clear();
    m_holdback64.clear();
    m_truePcm64.clear();
    m_demuxEof = false;
    m_decoderDrained = false;
    m_swrFlushed = false;
    m_sessionEof = false;
    m_isTruncated = false;
    m_isFinalized = false;
    m_useDoublePrecision = false;
    m_isFirstFrameInSession = true;
    m_initialPadding = 0;
    m_trailingPadding = 0;
    m_targetRawStartSample = 0;
    m_rawPcmSamplePosition = 0;
    m_timeBase = 0.0;
    m_nextExpectedTime = 0.0;
    m_sessionTrueSamplesProduced = 0;
    m_sessionDecodedPacketBytes = 0;
    m_cancelToken.reset();
    m_streamBuffer.reset();
}
bool BPBS_Decoder::open(const QString& filePath, BPBS_AudioMetadata& info, std::shared_ptr<BPBS_CancellationToken> token) {
    close();
    m_cancelToken = token;
    AVFormatContext* formatCtxRaw = avformat_alloc_context();
    if (!formatCtxRaw) return false;
    if (m_cancelToken) {
        formatCtxRaw->interrupt_callback.callback = BPBS_CancellationToken::ffmpegInterruptCallback;
        formatCtxRaw->interrupt_callback.opaque = m_cancelToken.get();
    }
    if (avformat_open_input(&formatCtxRaw, filePath.toUtf8().constData(), nullptr, nullptr) != 0) {
        avformat_free_context(formatCtxRaw);
        return false;
    }
    m_formatCtx.reset(formatCtxRaw);
    if (!setupDecoder(filePath, info)) {
        close();
        return false;
    }
    return true;
}
bool BPBS_Decoder::open(std::shared_ptr<BPBS_Buffer> buffer, const QString& filePathHint, BPBS_AudioMetadata& info, int codecIdHint, std::shared_ptr<BPBS_CancellationToken> token) {
    close();
    if (!buffer) return false;
    m_cancelToken = token;
    m_streamBuffer = buffer;
    int ioBufferSize = 65536;
    if (codecIdHint == AV_CODEC_ID_APE) {
        ioBufferSize = 4 * 1024 * 1024;
    }
    m_avioBuffer = (unsigned char*)av_malloc(ioBufferSize);
    if (!m_avioBuffer) return false;
    m_avioCtx = avio_alloc_context(
        m_avioBuffer, ioBufferSize,
        0,
        buffer.get(),
        read_packet_from_stream,
        nullptr,
        io_seek_packet
    );
    if (!m_avioCtx) {
        av_free(m_avioBuffer);
        m_avioBuffer = nullptr;
        return false;
    }
    AVFormatContext* formatCtxRaw = avformat_alloc_context();
    if (!formatCtxRaw) {
        close();
        return false;
    }
    formatCtxRaw->pb = m_avioCtx;
    formatCtxRaw->flags |= AVFMT_FLAG_CUSTOM_IO;
    if (m_cancelToken) {
        formatCtxRaw->interrupt_callback.callback = BPBS_CancellationToken::ffmpegInterruptCallback;
        formatCtxRaw->interrupt_callback.opaque = m_cancelToken.get();
    }
    if (avformat_open_input(&formatCtxRaw, filePathHint.toUtf8().constData(), nullptr, nullptr) != 0) {
        avformat_free_context(formatCtxRaw);
        close();
        return false;
    }
    m_formatCtx.reset(formatCtxRaw);
    if (!setupDecoder(filePathHint, info)) {
        close();
        return false;
    }
    return true;
}
bool BPBS_Decoder::setupDecoder(const QString& filePath, BPBS_AudioMetadata& info) {
    if (avformat_find_stream_info(m_formatCtx.get(), nullptr) < 0) return false;
    int bestStreamIdx = -1;
    for (unsigned int i = 0; i < m_formatCtx->nb_streams; ++i) {
        AVStream* st = m_formatCtx->streams[i];
        if (st->codecpar->codec_type == AVMEDIA_TYPE_AUDIO) {
            if (bestStreamIdx < 0) {
                bestStreamIdx = av_find_best_stream(m_formatCtx.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
            }
            BPBS_TrackInfo track;
            track.index = static_cast<int>(i);
            track.channels = st->codecpar->ch_layout.nb_channels;
            char buf[128] = { 0 };
            av_channel_layout_describe(&st->codecpar->ch_layout, buf, sizeof(buf));
            track.channelLayout = QString::fromUtf8(buf);
            for (int chIdx = 0; chIdx < track.channels; ++chIdx) {
                enum AVChannel chEnum = av_channel_layout_channel_from_index(&st->codecpar->ch_layout, chIdx);
                char nameBuf[32] = { 0 };
                av_channel_name(nameBuf, sizeof(nameBuf), chEnum);
                QString chName = QString::fromUtf8(nameBuf);
                if (chName.isEmpty()) chName = QString("%1").arg(chIdx + 1);
                track.channelNames.append(chName.toUpper());
            }
            const AVCodec* c = avcodec_find_decoder(st->codecpar->codec_id);
            track.codecName = c ? QString(c->name).toUpper() : "UNKNOWN";
            m_metadata.tracks.append(track);
        }
    }
    if (m_metadata.tracks.isEmpty()) return false;
    m_audioStreamIndex = (bestStreamIdx >= 0) ? bestStreamIdx : m_metadata.tracks.first().index;
    m_metadata.defaultTrackIndex = m_audioStreamIndex;
    AVStream* stream = m_formatCtx->streams[m_audioStreamIndex];
    const AVCodec* codec = avcodec_find_decoder(stream->codecpar->codec_id);
    if (!codec) return false;
    AVCodecContext* codecCtxRaw = avcodec_alloc_context3(codec);
    if (!codecCtxRaw) return false;
    m_codecCtx.reset(codecCtxRaw);
    if (avcodec_parameters_to_context(m_codecCtx.get(), stream->codecpar) < 0) return false;
    m_codecCtx->flags2 |= AV_CODEC_FLAG2_SKIP_MANUAL;
    m_codecCtx->thread_count = 1;
    if (avcodec_open2(m_codecCtx.get(), codec, nullptr) < 0) return false;
    m_metadata.filePath = filePath;
    m_metadata.fileSizeBytes = QFileInfo(filePath).size();
    m_metadata.formatName = m_formatCtx->iformat->name;
    m_metadata.formatLongName = m_formatCtx->iformat->long_name ? m_formatCtx->iformat->long_name : m_metadata.formatName;
    m_metadata.codecName = QString(codec->name).toUpper();
    m_metadata.codecLongName = codec->long_name ? codec->long_name : m_metadata.codecName;
    m_metadata.codecId = static_cast<int>(codec->id);
    m_metadata.sampleRateHz = m_codecCtx->sample_rate;
    m_metadata.bitrateBps = m_formatCtx->bit_rate;
    int bits = stream->codecpar->bits_per_raw_sample;
    if (bits <= 0) bits = av_get_bytes_per_sample(m_codecCtx->sample_fmt) * 8;
    if (bits <= 0) bits = 16;
    m_metadata.sourceBitDepth = bits;
    m_useDoublePrecision = (bits > 32) ||
                           (m_codecCtx->sample_fmt == AV_SAMPLE_FMT_DBL) ||
                           (m_codecCtx->sample_fmt == AV_SAMPLE_FMT_DBLP);
    AVChannelLayout outLayout = AV_CHANNEL_LAYOUT_MONO;
    AVSampleFormat outFmt = m_useDoublePrecision ? AV_SAMPLE_FMT_DBL : AV_SAMPLE_FMT_FLT;
    SwrContext* swrCtxRaw = nullptr;
    swr_alloc_set_opts2(&swrCtxRaw,
        &outLayout, outFmt, m_codecCtx->sample_rate,
        &m_codecCtx->ch_layout, m_codecCtx->sample_fmt, m_codecCtx->sample_rate,
        0, nullptr);
    if (!swrCtxRaw) return false;
    av_opt_set_int(swrCtxRaw, "linear_interp", 1, 0);
    av_opt_set_int(swrCtxRaw, "dither_scale", 0, 0);
    m_swrCtx.reset(swrCtxRaw);
    if (swr_init(m_swrCtx.get()) < 0) return false;
    m_frame.reset(av_frame_alloc());
    m_packet.reset(av_packet_alloc());
    if (!m_frame || !m_packet) return false;
    m_initialPadding = stream->codecpar->initial_padding;
    m_trailingPadding = stream->codecpar->trailing_padding;
    m_targetRawStartSample = m_initialPadding;
    m_timeBase = av_q2d(stream->time_base);
    m_nextExpectedTime = 0.0;
    m_rawPcmSamplePosition = 0;
    m_isFirstFrameInSession = true;
    m_demuxEof = false;
    m_decoderDrained = false;
    m_swrFlushed = false;
    m_sessionEof = false;
    m_isTruncated = false;
    m_isFinalized = false;
    m_sessionTrueSamplesProduced = 0;
    m_sessionDecodedPacketBytes = 0;
    m_holdback32.clear(); m_truePcm32.clear();
    m_holdback64.clear(); m_truePcm64.clear();
    double totalFileDuration = 0.0;
    if (m_formatCtx->duration != AV_NOPTS_VALUE) {
        totalFileDuration = m_formatCtx->duration / static_cast<double>(AV_TIME_BASE);
    } else if (stream->duration != AV_NOPTS_VALUE) {
        totalFileDuration = stream->duration * m_timeBase;
    }
    bool isSeekable = (m_avioCtx == nullptr);
    if (isSeekable && (codec->id == AV_CODEC_ID_AAC || codec->id == AV_CODEC_ID_MP3)) {
        int64_t hugeTimestamp = (stream->duration != AV_NOPTS_VALUE) ? stream->duration : (1LL << 60);
        if (av_seek_frame(m_formatCtx.get(), m_audioStreamIndex, hugeTimestamp, AVSEEK_FLAG_BACKWARD) >= 0) {
            BPBS_FFmpegRAII::PacketPtr tempPkt(av_packet_alloc());
            int64_t maxPts = 0;
            while (av_read_frame(m_formatCtx.get(), tempPkt.get()) >= 0) {
                if (tempPkt->stream_index == m_audioStreamIndex && tempPkt->pts != AV_NOPTS_VALUE) {
                    int64_t endPts = tempPkt->pts + tempPkt->duration;
                    if (endPts > maxPts) maxPts = endPts;
                }
                av_packet_unref(tempPkt.get());
            }
            if (maxPts > 0) totalFileDuration = maxPts * m_timeBase;
        }
        av_seek_frame(m_formatCtx.get(), m_audioStreamIndex, 0, AVSEEK_FLAG_BACKWARD);
        avcodec_flush_buffers(m_codecCtx.get());
    }
    m_metadata.durationSeconds = totalFileDuration;
    m_metadata.durationMicroseconds = static_cast<qint64>(std::llround(totalFileDuration * 1000000.0));
    m_metadata.totalAudioBytes = 0;
    m_metadata.totalSamples = 0;
    m_metadata.preciseDurationSeconds = 0.0;
    m_metadata.preciseBitrateBps = 0;
    auto readTag = [&](const char* key, QString& outStr) {
        AVDictionaryEntry* tag = av_dict_get(m_formatCtx->metadata, key, nullptr, 0);
        if (tag && strlen(tag->value) > 0) {
            outStr = TextEncodingHelper::decode(QByteArray(tag->value));
        }
    };
    readTag("title", m_metadata.title);
    readTag("artist", m_metadata.artist);
    readTag("album", m_metadata.album);
    AVDictionaryEntry* tagTrack = av_dict_get(m_formatCtx->metadata, "track", nullptr, 0);
    if (!tagTrack) tagTrack = av_dict_get(m_formatCtx->metadata, "tracknumber", nullptr, 0);
    if (tagTrack && strlen(tagTrack->value) > 0) {
        m_metadata.track = TextEncodingHelper::decode(QByteArray(tagTrack->value));
    }
    readTag("date", m_metadata.date);
    info = m_metadata;
    return true;
}
template <typename T>
void BPBS_Decoder::processDecodedFrame(AVFrame* frame, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm) {
    const AVFrameSideData* sd = av_frame_get_side_data(frame, AV_FRAME_DATA_SKIP_SAMPLES);
    if (sd && sd->size >= 10) {
        uint32_t skip_start = AV_RL32(sd->data);
        uint32_t skip_end = AV_RL32(sd->data + 4);
        if (skip_start > 0 && m_isFirstFrameInSession) {
            if (static_cast<int64_t>(skip_start) > m_initialPadding) {
                m_targetRawStartSample = skip_start;
                m_initialPadding = skip_start;
            }
        }
        if (skip_end > 0) m_trailingPadding = skip_end;
    }
    double frameStartTime = (frame->pts == AV_NOPTS_VALUE) ? m_nextExpectedTime : frame->pts * m_timeBase;
    double frameDuration = static_cast<double>(frame->nb_samples) / m_codecCtx->sample_rate;
    m_nextExpectedTime = frameStartTime + frameDuration;
    if (m_isFirstFrameInSession) {
        m_rawPcmSamplePosition = static_cast<int64_t>(std::llround(frameStartTime * m_codecCtx->sample_rate));
        if (m_rawPcmSamplePosition < 0) m_rawPcmSamplePosition = 0;
        m_isFirstFrameInSession = false;
    }
    int maxOut = swr_get_out_samples(m_swrCtx.get(), frame->nb_samples);
    if (maxOut <= 0) return;
    std::vector<T, AlignedAllocator<T, 64>> converted(maxOut);
    uint8_t* outData[1] = { reinterpret_cast<uint8_t*>(converted.data()) };
    int outSamples = swr_convert(m_swrCtx.get(), outData, maxOut, const_cast<const uint8_t**>(frame->data), frame->nb_samples);
    if (outSamples <= 0) return;
    pushRawToBoundary<T>(converted.data(), static_cast<size_t>(outSamples), holdback, truePcm);
}
template <typename T>
void BPBS_Decoder::pushRawToBoundary(const T* data, size_t count, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm) {
    if (count == 0 || m_sessionEof) return;
    const int64_t chunkStart = m_rawPcmSamplePosition;
    const int64_t chunkEnd = chunkStart + static_cast<int64_t>(count);
    size_t offset = 0;
    if (chunkStart < m_targetRawStartSample) {
        const int64_t toSkip = m_targetRawStartSample - chunkStart;
        offset = std::min(static_cast<size_t>(toSkip), count);
    }
    const size_t remainingCount = count - offset;
    m_rawPcmSamplePosition = chunkEnd;
    if (remainingCount == 0) return;
    holdback.insert(holdback.end(), data + offset, data + offset + remainingCount);
    const size_t MIN_HOLDBACK_LATENCY = 8192;
    size_t safeWaterMark = std::max(static_cast<size_t>(m_trailingPadding), MIN_HOLDBACK_LATENCY);
    if (holdback.size() > safeWaterMark) {
        size_t excess = holdback.size() - safeWaterMark;
        truePcm.insert(truePcm.end(), holdback.begin(), holdback.begin() + excess);
        m_sessionTrueSamplesProduced += excess;
        holdback.erase(holdback.begin(), holdback.begin() + excess);
    }
}
template <typename T>
void BPBS_Decoder::pumpDecoderT(std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm) {
    int ret = avcodec_receive_frame(m_codecCtx.get(), m_frame.get());
    if (ret >= 0) {
        processDecodedFrame<T>(m_frame.get(), holdback, truePcm);
        av_frame_unref(m_frame.get());
        return;
    }
    if (ret == AVERROR_EOF) {
        m_decoderDrained = true;
    } else if (ret < 0 && ret != AVERROR(EAGAIN)) {
        m_isTruncated = true;
        m_decoderDrained = true;
    }
    if (m_decoderDrained) {
        int delay = swr_get_delay(m_swrCtx.get(), m_codecCtx->sample_rate);
        if (delay > 0) {
            int maxOut = swr_get_out_samples(m_swrCtx.get(), delay);
            if (maxOut > 0) {
                std::vector<T, AlignedAllocator<T, 64>> flushBuf(maxOut);
                uint8_t* outData[1] = { reinterpret_cast<uint8_t*>(flushBuf.data()) };
                int outSamples = swr_convert(m_swrCtx.get(), outData, maxOut, nullptr, 0);
                if (outSamples > 0) {
                    pushRawToBoundary<T>(flushBuf.data(), static_cast<size_t>(outSamples), holdback, truePcm);
                    return;
                }
            }
        }
        m_swrFlushed = true;
        return;
    }
    if (!m_demuxEof) {
        ret = av_read_frame(m_formatCtx.get(), m_packet.get());
        if (ret < 0) {
            m_demuxEof = true;
            if (ret != AVERROR_EOF) {
                m_isTruncated = true;
            }
            int sendRet = avcodec_send_packet(m_codecCtx.get(), nullptr);
            if (sendRet < 0 && sendRet != AVERROR_EOF) {
                m_isTruncated = true;
                m_decoderDrained = true;
            }
        } else {
            if (m_packet->stream_index == m_audioStreamIndex) {
                m_sessionDecodedPacketBytes += m_packet->size;
                size_t sd_size = 0;
                uint8_t* sd = av_packet_get_side_data(m_packet.get(), AV_PKT_DATA_SKIP_SAMPLES, &sd_size);
                if (sd && sd_size >= 10) {
                    uint32_t skip_start = AV_RL32(sd);
                    uint32_t skip_end = AV_RL32(sd + 4);
                    if (skip_start > 0 && m_sessionTrueSamplesProduced == 0) {
                        if (static_cast<int64_t>(skip_start) > m_initialPadding) {
                            m_targetRawStartSample = skip_start;
                            m_initialPadding = skip_start;
                        }
                    }
                    if (skip_end > 0) m_trailingPadding = skip_end;
                }
                avcodec_send_packet(m_codecCtx.get(), m_packet.get());
            }
            av_packet_unref(m_packet.get());
        }
    }
}
template <typename T>
std::vector<T, AlignedAllocator<T, 64>> BPBS_Decoder::readChunkT(size_t minSamples, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm) {
    std::vector<T, AlignedAllocator<T, 64>> output;
    output.reserve(minSamples);
    while (truePcm.size() < minSamples && !m_sessionEof) {
        if (m_cancelToken && m_cancelToken->isCancelled()) {
            if (m_streamBuffer) m_streamBuffer->abort();
            return output;
        }
        if (!m_swrFlushed) {
            pumpDecoderT<T>(holdback, truePcm);
        }
        if (m_swrFlushed && !m_sessionEof) {
            size_t discardCount = std::min(holdback.size(), static_cast<size_t>(m_trailingPadding));
            size_t keepCount = holdback.size() - discardCount;
            if (keepCount > 0) {
                truePcm.insert(truePcm.end(), holdback.begin(), holdback.begin() + keepCount);
                m_sessionTrueSamplesProduced += keepCount;
            }
            holdback.clear();
            m_sessionEof = true;
            finalizeExactMetrics();
        }
        if (m_sessionEof) break;
    }
    size_t take = std::min(minSamples, truePcm.size());
    if (take > 0) {
        output.insert(output.end(), truePcm.begin(), truePcm.begin() + take);
        truePcm.erase(truePcm.begin(), truePcm.begin() + take);
    }
    return output;
}
void BPBS_Decoder::finalizeExactMetrics() {
    if (m_isFinalized) return;
    m_isFinalized = true;
    size_t holdbackSize = m_useDoublePrecision ? m_holdback64.size() : m_holdback32.size();
    if (holdbackSize > 0) {
        size_t discardCount = std::min(holdbackSize, static_cast<size_t>(m_trailingPadding));
        size_t keepCount = holdbackSize - discardCount;
        m_sessionTrueSamplesProduced += keepCount;
        m_holdback32.clear();
        m_holdback64.clear();
    }
    if (m_metadata.sampleRateHz <= 0 || m_sessionTrueSamplesProduced <= 0) return;
    m_metadata.totalSamples = m_sessionTrueSamplesProduced;
    m_metadata.totalAudioBytes = m_sessionDecodedPacketBytes;
    double exactDuration = static_cast<double>(m_sessionTrueSamplesProduced) / static_cast<double>(m_metadata.sampleRateHz);
        m_metadata.preciseDurationSeconds = exactDuration;
        m_metadata.durationSeconds = exactDuration;
        m_metadata.durationMicroseconds = static_cast<qint64>(std::llround(exactDuration * 1000000.0));
        m_metadata.preciseDurationText = BPBS_Utils::formatSamplesDuration(m_sessionTrueSamplesProduced, m_metadata.sampleRateHz);
        if (m_sessionDecodedPacketBytes > 0) {
            BPBS_Utils::PreciseBitRateResult res = BPBS_Utils::calculatePreciseBitRate(
                m_sessionDecodedPacketBytes,
                m_sessionTrueSamplesProduced,
                m_metadata.sampleRateHz
            );
            if (res.success) {
                m_metadata.bitrateBps = res.bitRateBps;
                m_metadata.preciseBitrateBps = res.bitRateKbpsText.toDouble() * 1000.0;
                m_metadata.preciseBitrateKbpsText = res.bitRateKbpsText;
            }
        }
}
BPBS_PcmVariant BPBS_Decoder::readNextChunk(size_t samplesToRead) {
    if (m_cancelToken && m_cancelToken->isCancelled()) {
        if (m_streamBuffer) m_streamBuffer->abort();
        return m_useDoublePrecision ? BPBS_PcmVariant(BPBS_Pcm64()) : BPBS_PcmVariant(BPBS_Pcm32());
    }
    if (!m_formatCtx) {
        return m_useDoublePrecision ? BPBS_PcmVariant(BPBS_Pcm64()) : BPBS_PcmVariant(BPBS_Pcm32());
    }
    if (m_useDoublePrecision) {
        return readChunkT<double>(samplesToRead, m_holdback64, m_truePcm64);
    } else {
        return readChunkT<float>(samplesToRead, m_holdback32, m_truePcm32);
    }
}