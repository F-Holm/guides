#!/usr/bin/env perl
# git-read.pl HASH: prints a loose object of the repository in the current
# folder, without using Git. (Perl comes with Git.)
use strict;
use warnings;
use Compress::Zlib qw(uncompress);
use Digest::SHA qw(sha1_hex);

my $hash = shift // die "usage: git-read.pl HASH\n";
$hash =~ /^[0-9a-f]{40}$/ or die "git-read.pl: expected the 40 digits of a SHA-1\n";

# The first two digits are a folder, and the other 38 the file.
my $path = ".git/objects/" . substr($hash, 0, 2) . "/" . substr($hash, 2);
open my $file, '<:raw', $path or die "git-read.pl: $path: $!\n";
my $data = uncompress(do { local $/; <$file> }) // die "git-read.pl: not zlib data\n";

# The name of an object is the hash of its contents.
sha1_hex($data) eq $hash or die "git-read.pl: the object is damaged\n";

# "TYPE SIZE\0CONTENTS"
my ($type, $size, $contents) = $data =~ /^(\w+) (\d+)\0(.*)$/s or die "git-read.pl: bad header\n";
length($contents) == $size or die "git-read.pl: wrong size\n";
print "$type, $size bytes\n";

if ($type ne 'tree') {
    print $contents;
    exit;
}
# A tree is a list of "MODE NAME\0" and the 20 bytes of a hash, in binary.
while ($contents =~ /\G(\d+) ([^\0]+)\0(.{20})/gs) {
    printf "%06s %s %s\n", $1, unpack('H*', $3), $2;
}
