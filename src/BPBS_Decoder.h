#pragma once
#include "BPBS_Types.h"
#include "BPBS_Buffer.h"
#include "BPBS_FFmpegRAII.h"
#include "BPBS_CancellationToken.h"
#include <memory>
#include <vector>
#include <cstdint>
struct AVFormatContext;
struct AVIOContext;
struct AVFrame;
class BPBS_Decoder {
public:
    BPBS_Decoder();
    ~BPBS_Decoder();
    bool open(const QString& filePath, BPBS_AudioMetadata& info, std::shared_ptr<BPBS_CancellationToken> token = nullptr);
    bool open(std::shared_ptr<BPBS_Buffer> buffer, const QString& filePathHint, BPBS_AudioMetadata& info, int codecIdHint = 0, std::shared_ptr<BPBS_CancellationToken> token = nullptr);
    BPBS_PcmVariant readNextChunk(size_t samplesToRead);
    void close();
    qint64 getTotalAudioBytes() const { return m_sessionDecodedPacketBytes; }
    bool isTruncated() const { return m_isTruncated; }
    void finalizeExactMetrics();
    const BPBS_AudioMetadata& getMetadata() {
        if (!m_isFinalized) {
            finalizeExactMetrics();
        }
        return m_metadata;
    }
private:
    bool setupDecoder(const QString& filePath, BPBS_AudioMetadata& info);
    template <typename T>
    void processDecodedFrame(AVFrame* frame, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm);
    template <typename T>
    void pushRawToBoundary(const T* data, size_t count, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm);
    template <typename T>
    void pumpDecoderT(std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm);
    template <typename T>
    std::vector<T, AlignedAllocator<T, 64>> readChunkT(size_t minSamples, std::vector<T, AlignedAllocator<T, 64>>& holdback, std::vector<T, AlignedAllocator<T, 64>>& truePcm);
    BPBS_FFmpegRAII::FormatContextPtr m_formatCtx;
    BPBS_FFmpegRAII::CodecContextPtr  m_codecCtx;
    BPBS_FFmpegRAII::SwrContextPtr    m_swrCtx;
    BPBS_FFmpegRAII::FramePtr         m_frame;
    BPBS_FFmpegRAII::PacketPtr        m_packet;
    unsigned char* m_avioBuffer = nullptr;
    AVIOContext*   m_avioCtx = nullptr;
    std::shared_ptr<BPBS_Buffer> m_streamBuffer;
    std::shared_ptr<BPBS_CancellationToken> m_cancelToken;
    BPBS_AudioMetadata m_metadata;
    int m_audioStreamIndex = -1;
    bool m_useDoublePrecision = false;
    int64_t m_initialPadding = 0;
    int64_t m_trailingPadding = 0;
    int64_t m_targetRawStartSample = 0;
    double m_timeBase = 0.0;
    double m_nextExpectedTime = 0.0;
    int64_t m_rawPcmSamplePosition = 0;
    int64_t m_sessionTrueSamplesProduced = 0;
    qint64  m_sessionDecodedPacketBytes = 0;
    bool m_isFirstFrameInSession = true;
    bool m_demuxEof = false;
    bool m_decoderDrained = false;
    bool m_swrFlushed = false;
    bool m_sessionEof = false;
    bool m_isTruncated = false;
    bool m_isFinalized = false;
    BPBS_Pcm32 m_holdback32;
    BPBS_Pcm32 m_truePcm32;
    BPBS_Pcm64 m_holdback64;
    BPBS_Pcm64 m_truePcm64;
};