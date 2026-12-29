/* Read a WMV through wmvcore's synchronous reader, as Resident Evil 5 does: YV12 pictures and sound, asked for as "the next of any stream".
 * Usage: wmv_frames FILE   Fails when there are no pictures or a sample comes more than a picture late: a sound packet's
 * last part may start just before the picture ahead of it. */
#define COBJMACROS
#include <initguid.h>
#include <windows.h>
#include <wmsdk.h>
#include <nserror.h>
#include <stdio.h>

static const QWORD picture_time = 340000; /* 100 ns units, at 30 pictures a second */

int wmain( int argc, WCHAR **argv )
{
    HRESULT (WINAPI *create)( IUnknown *, DWORD, IWMSyncReader ** );
    unsigned int pictures = 0, varied = 0, sounds = 0, late = 0;
    DWORD outputs = 0, formats, size, flags, output, i, j;
    QWORD time, duration, last = 0;
    IWMSyncReader *reader;
    INSSBuffer *buffer;
    WORD stream;
    BYTE *data;
    HRESULT hr;

    if (argc < 2) return 2;
    CoInitialize( NULL );
    create = (void *)GetProcAddress( LoadLibraryW( L"wmvcore.dll" ), "WMCreateSyncReader" );
    if (!create || FAILED(hr = create( NULL, WMT_RIGHT_PLAYBACK, &reader )) || FAILED(hr = IWMSyncReader_Open( reader, argv[1] )))
    {
        printf( "can't open\n" );
        return 1;
    }
    IWMSyncReader_GetOutputCount( reader, &outputs );
    for (i = 0; i < outputs; i++)
    {
        IWMSyncReader_GetOutputFormatCount( reader, i, &formats );
        for (j = 0; j < formats; j++)
        {
            BYTE type[1024];
            IWMOutputMediaProps *props;
            size = sizeof(type);
            IWMSyncReader_GetOutputFormat( reader, i, j, &props );
            IWMOutputMediaProps_GetMediaType( props, (WM_MEDIA_TYPE *)type, &size );
            if (((WM_MEDIA_TYPE *)type)->subtype.Data1 == MAKEFOURCC('Y','V','1','2')) IWMSyncReader_SetOutputProps( reader, i, props );
            IWMOutputMediaProps_Release( props );
        }
        IWMSyncReader_GetStreamNumberForOutput( reader, i, &stream );
        IWMSyncReader_SetReadStreamSamples( reader, stream, FALSE );
    }
    IWMSyncReader_SetRange( reader, 0, 0 );
    while (SUCCEEDED(hr = IWMSyncReader_GetNextSample( reader, 0, &buffer, &time, &duration, &flags, &output, &stream )))
    {
        INSSBuffer_GetBufferAndLength( buffer, &data, &size );
        if (time + picture_time < last) late++;
        if (time > last) last = time;
        if (size <= 16384) sounds++;
        else
        {
            pictures++;
            for (i = 1; i < size * 2 / 3; i++) if (data[i] != data[0]) { varied++; break; }
        }
        INSSBuffer_Release( buffer );
    }
    printf( "%u pictures (%u not one flat colour), %u sound samples, %u out of time order, end %#lx\n", pictures, varied, sounds, late, hr );
    return !(pictures && varied && !late && hr == NS_E_NO_MORE_SAMPLES);
}
