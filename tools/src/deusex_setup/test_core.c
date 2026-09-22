/* Checks deusex_setup_core.h on a computer against files made by the Python tools:
 *   test_core fire STOCK_FIRE_DLL EXPECTED
 *   test_core rut TRANSLATION_RUT_U MOD_DEUSEX_U EXPECTED
 *   test_core ini deusex|user IN EXPECTED
 * cc -Wall -Wextra -Werror -fsanitize=address,undefined -o test_core test_core.c */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "deusex_setup_core.h"

static uint8_t *load( const char *path, uint32_t *size )
{
    FILE *f = fopen( path, "rb" );
    uint8_t *data;
    long n;

    if (!f) { perror( path ); exit( 2 ); }
    fseek( f, 0, SEEK_END ); n = ftell( f ); fseek( f, 0, SEEK_SET );
    data = malloc( n + 1 );
    if (fread( data, 1, n, f ) != (size_t)n) { perror( path ); exit( 2 ); }
    fclose( f );
    *size = (uint32_t)n;
    return data;
}

static int same( const uint8_t *a, uint32_t na, const char *expected_path )
{
    uint32_t nb;
    uint8_t *b = load( expected_path, &nb );
    int ok = na == nb && !memcmp( a, b, na );

    if (!ok)
    {
        uint32_t i;
        for (i = 0; i < na && i < nb && a[i] == b[i]; i++) ;
        printf( "DIFFERS from %s: sizes %u/%u, first difference at %u\n", expected_path, na, nb, i );
        if (getenv( "TEST_CORE_DUMP" ))
        {
            FILE *f = fopen( getenv( "TEST_CORE_DUMP" ), "wb" );
            if (f) { fwrite( a, 1, na, f ); fclose( f ); }
        }
    }
    free( b );
    return ok;
}

int main( int argc, char **argv )
{
    uint32_t n, m;

    if (argc == 4 && !strcmp( argv[1], "fire" ))
    {
        uint8_t *in = load( argv[2], &n ), *out = malloc( FIRE_FIXED_SIZE );
        uint32_t *relocs = malloc( FIRE_MAX_RELOCS * sizeof(uint32_t) );
        int rc = fire_patch( in, n, out, relocs );
        printf( "fire_patch: %d\n", rc );
        return rc || !same( out, FIRE_FIXED_SIZE, argv[3] );
    }
    if (argc == 5 && !strcmp( argv[1], "rut" ))
    {
        uint8_t *rut = load( argv[2], &n ), *mod = load( argv[3], &m ), *out = malloc( MOD_U_SIZE );
        int rc = rut_build( rut, n, mod, m, out );
        printf( "rut_build: %d\n", rc );
        return rc || !same( out, MOD_U_SIZE, argv[4] );
    }
    if (argc == 5 && !strcmp( argv[1], "ini" ))
    {
        int user = !strcmp( argv[2], "user" );
        uint8_t *in = load( argv[3], &n ), *out = malloc( n + 4096 );
        struct ini_line *lines = malloc( INI_MAX_LINES * sizeof(*lines) );
        uint32_t size = ini_patch( in, n, out, n + 4096, user ? user_ini : deusex_ini,
                                   user ? 1 : sizeof(deusex_ini) / sizeof(deusex_ini[0]), lines );
        if (!size && n) { printf( "ini_patch failed\n" ); return 1; }
        return !same( out, size, argv[4] );
    }
    fprintf( stderr, "usage: see the comment at the top\n" );
    return 2;
}
