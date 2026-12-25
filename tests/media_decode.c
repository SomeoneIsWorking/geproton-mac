/* Decode a media file with Media Foundation's source reader, as FNA and many games do: every video frame and all the sound.
 * Usage: media_decode FILE [SECONDS]   with SECONDS the length it has to have */
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

static HRESULT read_stream( const WCHAR *url, DWORD stream, const GUID *major, const GUID *sub, double want )
{
    const char *name = stream == MF_SOURCE_READER_FIRST_VIDEO_STREAM ? "video" : "audio";
    unsigned int samples = 0, changed = 0, sum, last_sum = 0, flat = 0, jumps = 0;
    IMFSourceReader *reader;
    IMFMediaType *type;
    LONGLONG time, end = 0;
    HRESULT hr;

    if (FAILED(hr = MFCreateSourceReaderFromURL( url, NULL, &reader )))
    {
        printf( "%s: can't open, %#lx\n", name, hr );
        return hr;
    }
    IMFSourceReader_SetStreamSelection( reader, MF_SOURCE_READER_ALL_STREAMS, FALSE );
    IMFSourceReader_SetStreamSelection( reader, stream, TRUE );
    MFCreateMediaType( &type );
    IMFMediaType_SetGUID( type, &MF_MT_MAJOR_TYPE, major );
    IMFMediaType_SetGUID( type, &MF_MT_SUBTYPE, sub );
    if (FAILED(hr = IMFSourceReader_SetCurrentMediaType( reader, stream, NULL, type )))
        printf( "%s: no decoder, %#lx\n", name, hr );
    while (SUCCEEDED(hr))
    {
        IMFSample *sample = NULL;
        IMFMediaBuffer *buffer;
        DWORD flags = 0, size, i;
        BYTE *data, low = 255, high = 0;

        if (FAILED(hr = IMFSourceReader_ReadSample( reader, stream, 0, NULL, &flags, &time, &sample )))
            printf( "%s: read %#lx after %u samples\n", name, hr, samples );
        if (sample)
        {
            LONGLONG duration = 0;
            IMFSample_GetSampleDuration( sample, &duration );
            /* a sample has to start where the one before ended, give or take a video frame */
            if (samples && fabs( (time - end) / 1e7 ) > 0.1) jumps++;
            if (time + duration > end) end = time + duration;
            IMFSample_ConvertToContiguousBuffer( sample, &buffer );
            IMFMediaBuffer_Lock( buffer, &data, NULL, &size );
            for (sum = i = 0; i < size; i++)
            {
                sum = sum * 31 + data[i];
                if (data[i] < low) low = data[i];
                if (data[i] > high) high = data[i];
            }
            IMFMediaBuffer_Unlock( buffer );
            IMFMediaBuffer_Release( buffer );
            IMFSample_Release( sample );
            samples++;
            changed += sum != last_sum;
            flat += high - low < 16;
            last_sum = sum;
        }
        if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)) break;
    }
    printf( "%s: %u samples, %u differ from the one before, %u flat, %u jumps, %.2f s\n", name, samples, changed, flat, jumps, end / 1e7 );
    if (SUCCEEDED(hr) && (samples < 10 || jumps || changed < samples / 4 || flat > samples / 2 || (want && fabs( end / 1e7 - want ) > 0.3)))
        hr = E_FAIL;
    IMFMediaType_Release( type );
    IMFSourceReader_Release( reader );
    return hr;
}

int main( int argc, char **argv )
{
    double want = argc > 2 ? atof( argv[2] ) : 0;
    WCHAR url[MAX_PATH];
    HRESULT video, audio;

    if (argc < 2) return 2;
    MultiByteToWideChar( CP_ACP, 0, argv[1], -1, url, MAX_PATH );
    CoInitializeEx( NULL, COINIT_MULTITHREADED );
    MFStartup( MF_VERSION, MFSTARTUP_FULL );
    video = read_stream( url, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &MFMediaType_Video, &MFVideoFormat_NV12, want );
    audio = read_stream( url, MF_SOURCE_READER_FIRST_AUDIO_STREAM, &MFMediaType_Audio, &MFAudioFormat_PCM, want );
    MFShutdown();
    printf( "%s\n", FAILED(video) || FAILED(audio) ? "failed" : "passed" );
    return FAILED(video) || FAILED(audio);
}
