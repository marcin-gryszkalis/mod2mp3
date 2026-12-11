/**
 * mod2mp3, uses bass and lame
 * (c) Marcin Gryszkalis <mg@fork.pl>
 */

#include <sys/types.h>
#include <unistd.h>
#include <stdio.h>
#include <errno.h>
#include <signal.h>
#include <time.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include <bass.h>
#include <lame/lame.h>

#define ERROR_BASSMOD 1
#define ERROR_INPUT 2
#define ERROR_IO 3

// #define BUF_SIZE (1024*1024)
// 1 buffer 1/100s = 441*2*2 (stereo, 16bit)
#define BUF_SIZE (441*2*2)
// LAME needs at least 1.25*samples + 7200 bytes of output buffer
#define MP3BUF_SIZE (BUF_SIZE + 7200)
BYTE buf[BUF_SIZE];
BYTE dbuf[MP3BUF_SIZE];

/* display error messages */
__attribute__((noreturn)) void Error(const char *text)
{
    fprintf(stderr, "Error: %s (BASS error code %d)\n", text, BASS_ErrorGetCode());
    BASS_Free();
    exit(ERROR_BASSMOD);
}

void usage(void)
{
    fprintf(stderr, "\n"
        "Usage: mod2mp3 [-hqV] [-l num] [-t sec] [-f sec] [options] -o file.mp3 module\n"
        "\n"
        "  -o file    output file, - for standard output\n"
        "  -l num     play the song num times in total, inf for endless (requires -t);\n"
        "             default: play once, no looping\n"
        "  -t sec     convert only the first sec seconds of the song\n"
        "  -f sec     fade-out time; starts after the last loop (-l) or at the time limit (-t)\n"
        "  -a val     amplification, 0-100 (default: 50)\n"
        "  -p val     panning separation, 0-100 (default: 50, 100 = full separation)\n"
        "  -r mode    ramping: 0 - none, 1 - standard, 2 - sensitive (default)\n"
        "  -m mode    MOD playback mode: 0 - ProTracker (default), 1 - FastTracker\n"
        "  -s mode    surround: 0 - disabled (default), 1 - standard, 2 - extended\n"
        "  -L preset  LAME encoder preset: 0 - standard (default), 1 - extreme\n"
        "  -q         quiet, print only errors\n"
        "  -V         print version and exit\n"
        "  -h         show this help\n");

//      [-f format] [-p preset] [-L options]
//            "\t-p preset\t\tLAME preset\n"
//            "\t-L options\t\tLAME options\n"

/*            << "\t-v\t\tbe verbose (e.g. output each packet)" << endl
            << "\t-D\t\tenable debug output (you are not supposed to understand it)" << endl;*/

}

__attribute__((noreturn)) void die(const char *msg, int err) { fprintf(stderr, "Error: %s\n", msg); exit(err); }
__attribute__((noreturn)) void sdie(const char *msg, int err) { fprintf(stderr, "Error: %s: %s\n", msg, strerror(errno)); exit(err); }
__attribute__((noreturn)) void udie(const char *msg, int err) { fprintf(stderr, "Error: %s\n", msg); usage(); exit(err); }

int loops = 1;
static int quiet = 0;
void CALLBACK loopsync(HSYNC handle, DWORD channel, DWORD data, void *user)
{
    (void)handle; (void)channel; (void)data; (void)user;
    loops++;
}

int main(int argc, char **argv)
{
    int r;
    int opt;
    char *of = NULL;
    FILE *ofile = NULL;
    int loopcnt = 0;
    int timelen = 0;
    int fadeout = 0;
    int fadeout_buf_for_step = 1;
    int ramping = 2; // default is sensitive
    int modmode = 0; // default is protracker
    char *mod = NULL;
    int bassopt = 0;
    int surrmode = 0;
    int pansep = 50;
    int amplification = 50;
    DWORD pos = 0;
    int bufcnt = 0;

    int lamepreset = 0; // 0 -std, 1 - extreme

    lame_global_flags *gfp;

    HMUSIC hmusic;

    char rev[255] = "$Revision: 1.3 $";
    char *revp = NULL;

    rev[strlen(rev)-2] = '\0';
    revp = rev + 11; // skip prefix


    /* check that BASSMOD 2.0 was loaded */
    // printf("%x\n",BASS_GetVersion());
    // if (BASS_GetVersion()!=MAKELONG(2,4))
    //     die("BASSMOD version 2.1 was not loaded", ERROR_BASSMOD);

    if (!BASS_Init(0,44100,0,0,NULL))
        die("Cannot initialize BASS", ERROR_BASSMOD);


    while ((opt = getopt (argc, argv, "hqVo:l:t:f:r:m:s:a:p:L:")) != -1)
    {
        switch (opt)
        {
        case 'o':
            of = (char *)strdup(optarg);
            break;

        case 'l':
            if (strcmp(optarg, "inf") == 0)
                loopcnt = -1;
            else
                loopcnt = atoi(optarg);
            break;

        case 'f':
            fadeout = atoi(optarg);
            if (fadeout < 1)
                udie("Invalid fade-out time (-f): must be at least 1 second", ERROR_INPUT);
            break;

        case 't':
            timelen = atoi(optarg);
            if (timelen < 1)
                timelen = 1;
            break;

        case 'a':
            amplification = atoi(optarg);
            if (amplification < 0 || amplification > 100)
                udie("Invalid amplification (-a): must be between 0 and 100", ERROR_INPUT);
            break;

        case 'p':
            pansep = atoi(optarg);
            if (pansep < 0 || pansep > 100)
                udie("Invalid panning separation (-p): must be between 0 and 100", ERROR_INPUT);
            break;

        case 'r':
            ramping = atoi(optarg);
            if (ramping < 0 || ramping > 2)
                udie("Invalid ramping mode (-r): must be 0, 1 or 2", ERROR_INPUT);
            break;

        case 'm':
            modmode = atoi(optarg);
            if (modmode < 0 || modmode > 1)
                udie("Invalid MOD mode (-m): must be 0 or 1", ERROR_INPUT);
            break;

        case 's':
            surrmode = atoi(optarg);
            if (surrmode < 0 || surrmode > 2)
                udie("Invalid surround mode (-s): must be 0, 1 or 2", ERROR_INPUT);
            break;

        case 'L':
            lamepreset = atoi(optarg);
            if (lamepreset < 0 || lamepreset > 1)
                udie("Invalid LAME preset (-L): must be 0 or 1", ERROR_INPUT);
            break;

        case 'h':
            usage();
            exit(0);

/*        case 'v':
            g_verbose = true;
            break;
*/
        case 'q':
            quiet = 1;
            break;

        case 'V':
            printf("mod2mp3 v%s\n", revp);
            exit(0);
            break;

        case '?':
        default:
            udie("Unknown or incomplete command-line option", ERROR_INPUT);
        }
    }

    if (!quiet)
        fprintf(stderr, "mod2mp3 v%s\n", revp);

    // arguments validation
    mod = argv[optind];
    if (mod == NULL)
        udie("No module file specified", ERROR_INPUT);

    if (of == NULL)
        udie("No output file specified (-o)", ERROR_INPUT);


    bassopt |= BASS_MUSIC_CALCLEN;
    bassopt |= BASS_MUSIC_STOPBACK;
    bassopt |= BASS_MUSIC_DECODE;

    switch (ramping)
    {
        case 0: bassopt |= BASS_MUSIC_NONINTER; break;
        case 1: bassopt |= BASS_MUSIC_RAMP; break;
        case 2: bassopt |= BASS_MUSIC_RAMPS; break;
    }

    switch (modmode)
    {
        case 0: bassopt |= BASS_MUSIC_PT1MOD; break;
        case 1: bassopt |= BASS_MUSIC_FT2MOD; break;
    }

    switch (surrmode)
    {
        case 0: break;
        case 1: bassopt |= BASS_MUSIC_SURROUND; break;
        case 2: bassopt |= BASS_MUSIC_SURROUND2; break;
    }

    if (loopcnt != 0)
    {
        bassopt |= BASS_MUSIC_LOOP;
    }

    if (loopcnt == -1 && timelen == 0)
    {
        udie("Endless looping (-l inf) requires a time limit (-t), otherwise it would never finish", ERROR_INPUT);
    }

    if (fadeout > 0 && loopcnt == 0 && timelen == 0)
    {
        udie("Fade-out (-f) requires a loop count (-l) or a time limit (-t)", ERROR_INPUT);
    }

    if (fadeout > 0 && amplification > 0)
    {
        // we have 100 buffers per second, for amp=50 and fadeout=10 we have 1dec/20buf
        fadeout_buf_for_step = 100 * fadeout / amplification;
    }

    if ((hmusic = BASS_MusicLoad(FALSE, mod, 0, 0, bassopt, 0)) == 0)
    {
        switch (BASS_ErrorGetCode())
        {
            case BASS_ERROR_FILEOPEN: die("Cannot open module", ERROR_BASSMOD);
            case BASS_ERROR_FILEFORM: die("Cannot recognize module format", ERROR_BASSMOD);
            case BASS_ERROR_MEM: die("Not enough memory to load module", ERROR_BASSMOD);
            default: Error("Cannot load module");
        }
   }

    BASS_ChannelSetAttribute(hmusic, BASS_ATTRIB_MUSIC_PANSEP, (float)pansep);
    BASS_ChannelSetAttribute(hmusic, BASS_ATTRIB_MUSIC_AMPLIFY, (float)amplification);

    if (loopcnt != 0)
    {
        r = BASS_ChannelSetSync(hmusic, BASS_SYNC_END, 0, &loopsync, 0);
        if (r==0) fprintf(stderr, "Warning: cannot set loop sync, looping may not stop (BASS error code %d)\n", BASS_ErrorGetCode());
    }

    if (strcmp(of, "-") == 0)
    ofile = stdout;
    else
    {
        ofile = fopen(of, "w+b");
        if (ofile == NULL)
        sdie("Cannot open output file for writing", ERROR_IO);
    }

    gfp = lame_init();

    lame_set_num_channels(gfp,2);
    lame_set_in_samplerate(gfp,44100);
    lame_set_brate(gfp,128);
    lame_set_mode(gfp,1);
    // lame_set_quality(gfp,2);   /* 2=high  5 = medium  7=low */

    if (lamepreset == 0)
        lame_set_preset(gfp, STANDARD);
    else
        lame_set_preset(gfp, EXTREME);

// * MOD message/instrument/sample text retrieval, merged with stream tag retrieval function
//         BASS_ChannelGetTags
//         BASS_TAG_MUSIC_NAME/MESSAGE/INST/SAMPLE (BASS_ChannelGetTags types)
//         BASS_MusicGetName *removed*
//         BASS_StreamGetTags *removed*

    id3tag_set_title(gfp, BASS_ChannelGetTags(hmusic, BASS_TAG_MUSIC_NAME));

    /* ret_code = */lame_init_params(gfp);

    if (!quiet)
        fprintf(stderr, "decoding \"%s\" [%d order(s)]\n\n", BASS_ChannelGetTags(hmusic, BASS_TAG_MUSIC_NAME), (int)BASS_ChannelGetLength(hmusic, BASS_POS_MUSIC_ORDER));

    // total time shown in progress: -t limit if given, otherwise the
    // module length (single pass, known thanks to BASS_MUSIC_CALCLEN)
    int totaltime = timelen;
    if (totaltime == 0 && loopcnt == 0)
    {
        QWORD len = BASS_ChannelGetLength(hmusic, BASS_POS_BYTE);
        if (len != (QWORD)-1)
            totaltime = (int)(BASS_ChannelBytes2Seconds(hmusic, len) + 0.5);
    }

    while (1)
    {
        bufcnt++;

        r = (int)BASS_ChannelGetData(hmusic, buf, BUF_SIZE);
        if (r < 0)
            break;
    // err code = BASS_ERROR_NOPLAY

        pos = BASS_ChannelGetPosition(hmusic, BASS_POS_MUSIC_ORDER);

        if ((loopcnt > 0 && loops > loopcnt) || (timelen > 0 && bufcnt > timelen*100))
        {
            if (fadeout > 0)
            {
                if (amplification == 0)
                    break;
            }
            else
                break;

            if (bufcnt % fadeout_buf_for_step == 0)
            {
                amplification--;
                BASS_ChannelSetAttribute(hmusic, BASS_ATTRIB_MUSIC_AMPLIFY, (float)amplification);
            }

            if (!quiet && bufcnt%50 == 0)
                fprintf(stderr, "fadeout %02d, pos: %03d.%03d                                         \r",
                    amplification, LOWORD(pos),HIWORD(pos));
        }
        else
        {
            if (!quiet && bufcnt%50 == 0)
            {
                if (loopcnt > 0)
                    fprintf(stderr, "loop (%d of %d), ", loops, loopcnt);
                else if (loopcnt == -1)
                    fprintf(stderr, "loop (%d), ", loops);

                if (totaltime > 0)
                    fprintf(stderr, "time (%d of %d)", bufcnt/100, totaltime);
                else
                    fprintf(stderr, "time (%d)", bufcnt/100);

                fprintf(stderr, ", pos: %03d.%03d                                         \r",
                    LOWORD(pos),HIWORD(pos));
            }
        }

        int n = lame_encode_buffer_interleaved(gfp, (short int *)buf, r/4, dbuf, MP3BUF_SIZE);
        if (n > 0)
            fwrite(dbuf, 1, n, ofile);
        fflush(stderr);
    }

    // flush
    int n = lame_encode_flush(gfp, dbuf, MP3BUF_SIZE);
    if (n > 0)
        fwrite(dbuf, 1, n, ofile);
    if (ofile != stdout) // needs a readable, seekable file
        lame_mp3_tags_fid(gfp, ofile);

    BASS_Free();

    fclose(ofile);
    lame_close(gfp);

    return 0;
}
