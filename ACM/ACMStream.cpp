/**
 *
 * Lame ACM wrapper, encode/decode MP3 based RIFF/AVI files in MS Windows
 *
 *  Copyright (c) 2002 Steve Lhomme <steve.lhomme at free.fr>
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation; either
 * version 2.1 of the License, or (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 */
 
/*!
	\author Steve Lhomme
	\version \$Id$
*/

#if !defined(STRICT)
#define STRICT
#endif // STRICT

#include <assert.h>
#include <windows.h>

#include "adebug.h"

#include "ACMStream.h"

#include <lame.h>

// static methods

ACMStream * ACMStream::Create()
{
	ACMStream * Result;

	Result = new ACMStream;

	return Result;
}

const bool ACMStream::Erase(const ACMStream * a_ACMStream)
{
	delete a_ACMStream;
	return true;
}

// class methods

ACMStream::ACMStream() :
 m_WorkingBufferUseSize(0),
 gfp(NULL),
 my_InputFormatTag(WAVE_FORMAT_PCM),
 my_InputBitsPerSample(16),
 my_Flushed(false),
 my_TotalInputSamplesPerChannel(0)
{
	 /// \todo get the debug level from the registry
my_debug = new ADbg(DEBUG_LEVEL_CREATION);
	if (my_debug != NULL) {
		unsigned char DebugFileName[512];

		my_debug->setPrefix("LAMEstream"); /// \todo get it from the registry
my_debug->setIncludeTime(true);  /// \todo get it from the registry

// Check in the registry if we have to Output Debug information
DebugFileName[0] = '\0';

		HKEY OssKey;
		if (RegOpenKeyEx( HKEY_LOCAL_MACHINE, "SOFTWARE\\MUKOLI", 0, KEY_READ , &OssKey ) == ERROR_SUCCESS) {
			DWORD DataType;
			DWORD DebugFileNameSize = 512;
			if (RegQueryValueEx( OssKey, "DebugFile", NULL, &DataType, DebugFileName, &DebugFileNameSize ) == ERROR_SUCCESS) {
				if (DataType == REG_SZ) {
					my_debug->setUseFile(true);
					my_debug->setDebugFile((char *)DebugFileName);
					my_debug->OutPut("Debug file is %s",(char *)DebugFileName);
				}
			}
		}
		my_debug->OutPut(DEBUG_LEVEL_FUNC_START, "ACMStream Creation (0X%08X)",this);
	}
	else {
		ADbg debug;
		debug.OutPut("ACMStream::ACMACMStream : Impossible to create my_debug");
	}

}

ACMStream::~ACMStream()
{
        // release memory - encoding is finished
	if (gfp) lame_close( gfp );

	if (my_debug != NULL)
	{
		my_debug->OutPut(DEBUG_LEVEL_FUNC_START, "ACMStream Deletion (0X%08X)",this);
		delete my_debug;
	}
}

bool ACMStream::init(const int nSamplesPerSec, const int nOutputSamplesPerSec, const int nChannels, const int nAvgBytesPerSec, const vbr_mode mode, const WORD inputFormatTag, const WORD inputBitsPerSample)
{
	bool bResult = false;

	my_SamplesPerSec  = nSamplesPerSec;
	my_OutBytesPerSec = nOutputSamplesPerSec;
	my_Channels       = nChannels;
	my_AvgBytesPerSec = nAvgBytesPerSec;
	my_VBRMode = mode;
	my_InputFormatTag = inputFormatTag;
	my_InputBitsPerSample = inputBitsPerSample;

	bResult = true;

	return bResult;

}

bool ACMStream::open(const AEncodeProperties & the_Properties)
{
	bool bResult = false;

	// Initialise one LAME encoder for the lifetime of this ACM stream.
	if (gfp != NULL)
		return true;

	gfp = lame_init();
	if (gfp == NULL)
		return false;

	my_Flushed = false;
	my_TotalInputSamplesPerChannel = 0;

	// Set input sample frequency
	lame_set_in_samplerate( gfp, my_SamplesPerSec );

	// Set output sample frequency
	lame_set_out_samplerate( gfp, my_OutBytesPerSec );

	lame_set_num_channels( gfp, my_Channels );
	if (my_Channels == 1)
		lame_set_mode( gfp, MONO );
	else
		lame_set_mode( gfp, (MPEG_mode_e)the_Properties.GetChannelModeValue()) ; /// \todo Get the mode from the default configuration

//	lame_set_VBR( gfp, vbr_off ); /// \note VBR not supported for the moment
	lame_set_VBR( gfp, my_VBRMode ); /// \note VBR not supported for the moment
	
	if (my_VBRMode == vbr_abr)
	{
		const int targetKbps =
			(my_AvgBytesPerSec * 8 + 500) / 1000;

		lame_set_VBR_q( gfp, 1 );
		lame_set_VBR_mean_bitrate_kbps( gfp, targetKbps );
		lame_set_VBR_hard_min( gfp, 0 );

		if (24000 > lame_get_in_samplerate( gfp ))
		{
			// For MPEG-II / MPEG-2.5
			lame_set_VBR_min_bitrate_kbps( gfp, 8 );
			lame_set_VBR_max_bitrate_kbps( gfp, 160 );
		}
		else
		{
			// For MPEG-I
			lame_set_VBR_min_bitrate_kbps( gfp, 32 );
			lame_set_VBR_max_bitrate_kbps( gfp, 320 );
		}
	}

	// Set bitrate
	lame_set_brate( gfp, my_AvgBytesPerSec * 8 / 1000 );

	/// \todo Get the mode from the default configuration
	// Set copyright flag?
	lame_set_copyright( gfp, the_Properties.GetCopyrightMode()?1:0 );
	// Do we have to tag  it as non original 
	lame_set_original( gfp, the_Properties.GetOriginalMode()?1:0 );
	// Add CRC?
	lame_set_error_protection( gfp, the_Properties.GetCRCMode()?1:0 );
	// Set private bit?
	lame_set_extension( gfp, the_Properties.GetPrivateMode()?1:0 );
	// INFO tag support not possible in ACM - it requires rewinding 
        // output stream to the beginning after encoding is finished.   
	lame_set_bWriteVbrTag( gfp, 0 );

	if (0 != lame_init_params(gfp))
	{
	        lame_close(gfp);
	        gfp = NULL;
	        return false;
	}

	if (0 == lame_get_version(gfp))
		my_SamplesPerBlock = 576 * lame_get_num_channels(gfp);
	else
		my_SamplesPerBlock = 1152 * lame_get_num_channels(gfp);

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "version                =%d",lame_get_version( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Layer                  =3");
	switch ( lame_get_mode( gfp ) )
	{
		case STEREO:       my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "mode                   =Stereo" ); break;
		case JOINT_STEREO: my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "mode                   =Joint-Stereo" ); break;
		case DUAL_CHANNEL: my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "mode                   =Forced Stereo" ); break;
		case MONO:         my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "mode                   =Mono" ); break;
		case NOT_SET:      /* FALLTROUGH */
		default:           my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "mode                   =Error (unknown)" ); break;
	}

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "sampling frequency     =%.1f kHz", lame_get_in_samplerate( gfp ) /1000.0 );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "bitrate                =%d kbps", lame_get_brate( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Vbr Min bitrate        =%d kbps", lame_get_VBR_min_bitrate_kbps( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Vbr Max bitrate        =%d kbps", lame_get_VBR_max_bitrate_kbps( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Quality Setting        =%d", lame_get_quality( gfp ) );

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Low pass frequency     =%d", lame_get_lowpassfreq( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Low pass width         =%d", lame_get_lowpasswidth( gfp ) );

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "High pass frequency    =%d", lame_get_highpassfreq( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "High pass width        =%d", lame_get_highpasswidth( gfp ) );

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "No Short Blocks        =%d", lame_get_no_short_blocks( gfp ) );

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "de-emphasis            =%d", lame_get_emphasis( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "private flag           =%d", lame_get_extension( gfp ) );

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "copyright flag         =%d", lame_get_copyright( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "original flag          =%d",	lame_get_original( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "CRC                    =%s", lame_get_error_protection( gfp ) ? "on" : "off" );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Fast mode              =%s", ( lame_get_quality( gfp ) )? "enabled" : "disabled" );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Force mid/side stereo  =%s", ( lame_get_force_ms( gfp ) )?"enabled":"disabled" );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Disable Resorvoir      =%d", lame_get_disable_reservoir( gfp ) );
	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "VBR                    =%s, VBR_q =%d, VBR method =",
					( lame_get_VBR( gfp ) !=vbr_off ) ? "enabled": "disabled",
		            lame_get_VBR_q( gfp ) );

	switch ( lame_get_VBR( gfp ) )
	{
		case vbr_off:	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "vbr_off" );	break;
		case vbr_mt :	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "vbr_mt" );	break;
		case vbr_rh :	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "vbr_rh" );	break;
		case vbr_mtrh:	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "vbr_mtrh" );	break;
		case vbr_abr: 
			my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG,  "vbr_abr (average bitrate %d kbps)", lame_get_VBR_mean_bitrate_kbps( gfp ) );
		break;
		default:
			my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "error, unknown VBR setting");
		break;
	}

	my_debug->OutPut(DEBUG_LEVEL_FUNC_DEBUG, "Write VBR Header       =%s\n", ( lame_get_bWriteVbrTag( gfp ) ) ?"Yes":"No");

#ifdef FROM_DLL
beConfig.format.LHV1.dwReSampleRate		= my_OutBytesPerSec;	  // force the user resampling
#endif // FROM_DLL

	bResult = true;

	return bResult;
}

DWORD ACMStream::GetOutputSizeForInput(const DWORD the_SrcLength) const
{
/*	double OutputInputRatio;

	if (my_VBRMode == vbr_off)
		OutputInputRatio = double(my_AvgBytesPerSec) / double(my_OutBytesPerSec * 2);
	else // reserve the space for 320 kbps
		OutputInputRatio = 40000.0 / double(my_OutBytesPerSec * 2);

	OutputInputRatio *= 1.15; // allow 15% more*/

    DWORD Result;

//	Result = DWORD(double(the_SrcLength) * OutputInputRatio);
    Result = DWORD(1.25*the_SrcLength + 7200);

my_debug->OutPut(DEBUG_LEVEL_FUNC_CODE, "Result = %d",Result);

	return Result;
}

bool ACMStream::ConvertBuffer(LPACMDRVSTREAMHEADER a_StreamHeader)
{
	if (gfp == NULL || a_StreamHeader == NULL)
		return false;

	a_StreamHeader->cbSrcLengthUsed = 0;
	a_StreamHeader->cbDstLengthUsed = 0;

	const bool isEnd =
		(a_StreamHeader->fdwConvert & ACM_STREAMCONVERTF_END) != 0;

	// A zero-length END call is valid. It may not provide a source pointer.
	if (a_StreamHeader->pbDst == NULL ||
		(a_StreamHeader->cbSrcLength != 0 && a_StreamHeader->pbSrc == NULL))
	{
		return false;
	}

	// Do not submit more PCM after LAME has already been flushed.
	if (my_Flushed)
	{
		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"Convert received after stream flush: src=%lu flags=0x%08lX",
			a_StreamHeader->cbSrcLength,
			a_StreamHeader->fdwConvert);

		// Some ACM hosts issue a second empty END call. Treat that as success,
		// but do not call lame_encode_flush() again.
		return (isEnd && a_StreamHeader->cbSrcLength == 0);
	}

	const bool isFloat =
		(my_InputFormatTag == WAVE_FORMAT_IEEE_FLOAT &&
		 my_InputBitsPerSample == 32);

	const bool isPcm16 =
		(my_InputFormatTag == WAVE_FORMAT_PCM &&
		 my_InputBitsPerSample == 16);

	if (!isFloat && !isPcm16)
		return false;

	const DWORD bytesPerSample =
		isFloat ? static_cast<DWORD>(sizeof(float))
		        : static_cast<DWORD>(sizeof(short));

	const DWORD channels =
		static_cast<DWORD>(lame_get_num_channels(gfp));

	const DWORD bytesPerSampleFrame = bytesPerSample * channels;

	if (bytesPerSampleFrame == 0 ||
		(a_StreamHeader->cbSrcLength % bytesPerSampleFrame) != 0)
	{
		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"Invalid source length: src=%lu frameBytes=%lu",
			a_StreamHeader->cbSrcLength,
			bytesPerSampleFrame);
		return false;
	}

	const int samplesPerChannel =
		static_cast<int>(a_StreamHeader->cbSrcLength / bytesPerSampleFrame);

	my_debug->OutPut(
		DEBUG_LEVEL_FUNC_CODE,
		"Convert begin: src=%lu dst=%lu samples/ch=%d channels=%lu inputTag=0x%04X bits=%u flags=0x%08lX",
		a_StreamHeader->cbSrcLength,
		a_StreamHeader->cbDstLength,
		samplesPerChannel,
		channels,
		static_cast<unsigned int>(my_InputFormatTag),
		static_cast<unsigned int>(my_InputBitsPerSample),
		a_StreamHeader->fdwConvert);

	int encodedBytes = 0;

	if (samplesPerChannel > 0)
	{
		if (isFloat)
		{
			const float *pcm =
				reinterpret_cast<const float *>(a_StreamHeader->pbSrc);

			if (channels == 1)
			{
				encodedBytes = lame_encode_buffer_ieee_float(
					gfp, pcm, pcm, samplesPerChannel,
					a_StreamHeader->pbDst,
					static_cast<int>(a_StreamHeader->cbDstLength));
			}
			else
			{
				encodedBytes = lame_encode_buffer_interleaved_ieee_float(
					gfp, pcm, samplesPerChannel,
					a_StreamHeader->pbDst,
					static_cast<int>(a_StreamHeader->cbDstLength));
			}
		}
		else
		{
			short *pcm = reinterpret_cast<short *>(a_StreamHeader->pbSrc);

			if (channels == 1)
			{
				encodedBytes = lame_encode_buffer(
					gfp, pcm, pcm, samplesPerChannel,
					a_StreamHeader->pbDst,
					static_cast<int>(a_StreamHeader->cbDstLength));
			}
			else
			{
				encodedBytes = lame_encode_buffer_interleaved(
					gfp, pcm, samplesPerChannel,
					a_StreamHeader->pbDst,
					static_cast<int>(a_StreamHeader->cbDstLength));
			}
		}

		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"LAME encode returned %d byte(s)",
			encodedBytes);

		if (encodedBytes < 0)
		{
			my_debug->OutPut(
				DEBUG_LEVEL_FUNC_CODE,
				"LAME encode failed with error %d; source not consumed",
				encodedBytes);
			return false;
		}

		// LAME accepts the complete PCM block whenever its encode call succeeds.
		a_StreamHeader->cbSrcLengthUsed = a_StreamHeader->cbSrcLength;
		my_TotalInputSamplesPerChannel +=
			static_cast<unsigned __int64>(samplesPerChannel);
	}

	DWORD totalOutput = static_cast<DWORD>(encodedBytes);

	if (isEnd)
	{
		if (totalOutput > a_StreamHeader->cbDstLength)
			return false;

		const DWORD remaining = a_StreamHeader->cbDstLength - totalOutput;

		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"END flag received: flushing with %lu destination byte(s) remaining",
			remaining);

		const int flushedBytes = lame_encode_flush(
			gfp,
			a_StreamHeader->pbDst + totalOutput,
			static_cast<int>(remaining));

		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"LAME flush returned %d byte(s)",
			flushedBytes);

		if (flushedBytes < 0)
		{
			my_debug->OutPut(
				DEBUG_LEVEL_FUNC_CODE,
				"LAME flush failed with error %d",
				flushedBytes);
			return false;
		}

		totalOutput += static_cast<DWORD>(flushedBytes);
		my_Flushed = true;

		const double inputDuration =
			(my_SamplesPerSec > 0)
			? static_cast<double>(my_TotalInputSamplesPerChannel) /
			  static_cast<double>(my_SamplesPerSec)
			: 0.0;

		my_debug->OutPut(
			DEBUG_LEVEL_FUNC_CODE,
			"Stream flushed: total input samples/ch=%I64u input duration=%.6f sec",
			my_TotalInputSamplesPerChannel,
			inputDuration);
	}

	if (totalOutput > a_StreamHeader->cbDstLength)
		return false;

	a_StreamHeader->cbDstLengthUsed = totalOutput;

	my_debug->OutPut(
		DEBUG_LEVEL_FUNC_CODE,
		"Convert end: srcUsed=%lu dstUsed=%lu totalSamples/ch=%I64u",
		a_StreamHeader->cbSrcLengthUsed,
		a_StreamHeader->cbDstLengthUsed,
		my_TotalInputSamplesPerChannel);

	return true;
}

/* map frequency to a valid MP3 sample frequency
 *
 * Robert Hegemann 2000-07-01
 */
static int
map2MP3Frequency(int freq)
{
    if (freq <= 8000)
        return 8000;
    if (freq <= 11025)
        return 11025;
    if (freq <= 12000)
        return 12000;
    if (freq <= 16000)
        return 16000;
    if (freq <= 22050)
        return 22050;
    if (freq <= 24000)
        return 24000;
    if (freq <= 32000)
        return 32000;
    if (freq <= 44100)
        return 44100;

    return 48000;
}


unsigned int ACMStream::GetOutputSampleRate(int samples_per_sec, int bitrate, int channels)
{
    if (bitrate==0)
        bitrate = (64000*channels)/8;
  
        /// \todo pass through the same LAME routine
	unsigned int OutputFrequency;
	double compression_ratio = double(samples_per_sec * 16 * channels / (bitrate * 8));
	if (compression_ratio > 13.)
		OutputFrequency = map2MP3Frequency( (10. * bitrate * 8) / (16 * channels));
	else
		OutputFrequency = map2MP3Frequency( 0.97 * samples_per_sec );

	return OutputFrequency;

}

