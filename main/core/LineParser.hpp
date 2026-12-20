#pragma once

#include <cstddef>
#include <cstdint>

class LineParser
{
public:
    static constexpr size_t MaxLength = 128;

    enum class Mode{ Newline, SopEop };

    struct Config {
        Mode mode = Mode::Newline;

        uint8_t sop = '<';
        uint8_t eop = '>';
    };

    LineParser() = default;

    explicit LineParser(const Config& config) : config_(config){}

    // Feed one byte into the parser
    // Returns true when a complete line is available
    bool push(uint8_t byte)
    {
        if(config_.mode == Mode::SopEop)
        { return pushPacket(byte); }
        return pushLine(byte);
    }
        

    const char* line() const{ return buffer_; }
    size_t length() const{ return completeLength_; }
    void reset(){
        length_ = 0;
        completeLength_ = 0;
        receiving_ = false;
        overflow_ = false;
    }
private:
    bool pushLine(uint8_t byte){
        if(byte == '\n'){
            // Discard an oversized line
            if(overflow_){
                reset();
                return false;
            }

            buffer_[length_] = '\0';
            completeLength_ = length_;
            length_ = 0;

            return true;
        }

        // Ignore carriage returns
        if(byte == '\r') { return false; }

        return append(byte);
    }

    bool pushPacket(uint8_t byte){
        // SOP begins a new packet
        if(byte == config_.sop)
        {
            // A new SOP arrived before the previous packet ended
            if(receiving_){ ++packetsResynced_; }
            length_ = 0;
            receiving_ = true;
            overflow_ = false;
            return false;
        }
        // Ignore bytes until SOP arrives
        if(!receiving_){ return false; }

        // EOP completes the packet
        if(byte == config_.eop)
        {
            if(overflow_){
                reset();
                return false;
            }

            buffer_[length_] = '\0';
            completeLength_ = length_;

            length_ = 0;
            receiving_ = false;

            ++packetsReceived_;

            return true;
        }

        // Ignore remaining bytes of oversized packets
        if(overflow_){ return false; }

        return append(byte);
    }

    bool append(uint8_t byte){

        if(length_ >= MaxLength -1){
            if(!overflow_){ ++packetsOverflowed_; }
            overflow_ = true;
            return false;
        }

        buffer_[length_++] = static_cast<char>(byte);

        return false;
    }

    uint32_t packetsReceived() const { return packetsReceived_; }

    uint32_t packetsOverflowed() const { return packetsOverflowed_; }

    uint32_t packetsResynced() const { return packetsResynced_; }

    Config config_{};

    char buffer_[MaxLength] = {};

    size_t length_ = 0;
    size_t completeLength_ = 0;

    bool receiving_ = false;
    bool overflow_ = false;

private:

    uint32_t packetsReceived_ = 0;
    uint32_t packetsOverflowed_ = 0;
    uint32_t packetsResynced_ = 0;

};