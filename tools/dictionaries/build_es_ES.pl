#!/usr/bin/perl
# Builds resources/dictionaries/es_ES.txt and es_ES_names.txt, the Spanish
# word list. Kept ASCII. Same approach as build_de_DE.pl and build_en_US.pl.
#
# Inputs, downloaded (not in the repo):
#   es_full.txt        hermitdave/FrequencyWords content/2018/es (CC BY-SA 4.0):
#                      lowercase forms with OpenSubtitles counts
#   spa_sentences.tsv  Tatoeba per-language export, "id<TAB>spa<TAB>text"
#                      (CC BY 2.0 FR) - only per-word statistics are taken:
#                      how each word is cased mid-sentence, and whether
#                      edited sentences use it at all
#   eswiki.txt         IlyaSemenov/wikipedia-word-frequency, eswiki (CC BY-SA):
#                      "word count" per line from Spanish Wikipedia - only to
#                      tell a misplaced accent ("t\x{e1}mbien") from a real word
# and from the repo: en_US.txt (English words need evidence they're used in
# Spanish text).
#
#   perl build_es_ES.pl es_full.txt spa_sentences.tsv eswiki.txt en_US.txt WORDS OUT NAMES_OUT [HOLDOUT]
#
# HOLDOUT: optional file that gets every 10th Tatoeba sentence, left out of
# every count, for measuring the result fairly.
use strict;
use warnings;
use open qw(:std :encoding(UTF-8));

my ($fullPath, $tatoebaPath, $wikiPath, $englishPath, $maxWords, $outPath, $namesOutPath, $holdoutPath) = @ARGV;
die "usage: build_es_ES.pl es_full.txt spa_sentences.tsv eswiki.txt en_US.txt WORDS OUT NAMES_OUT [HOLDOUT]\n"
    unless defined $namesOutPath;

# a-z, the five accented vowels, u with diaeresis, n with tilde.
my $accented = "\x{e1}\x{e9}\x{ed}\x{f3}\x{fa}\x{fc}\x{f1}";
my $letters = qr/^[a-z$accented]+$/;
my %plain = ("\x{e1}" => 'a', "\x{e9}" => 'e', "\x{ed}" => 'i', "\x{f3}" => 'o', "\x{fa}" => 'u',
    "\x{fc}" => 'u', "\x{f1}" => 'n');
my %accentsOf;
push @{ $accentsOf{$plain{$_}} }, $_ for sort keys %plain;

my %english;
open my $en, '<', $englishPath or die "$englishPath: $!";
while (<$en>) { my ($w) = split; $english{lc $w} = 1 if defined $w; }
close $en;

# Tatoeba: how each word is written when it isn't starting a sentence, a
# question or exclamation (the opening marks start one too) or a quote -
# Spanish capitalizes proper nouns there and nothing else (not weekdays,
# months or languages).
my (%lowerCount, %capCount, %seen);
my $holdout;
if (defined $holdoutPath) { open $holdout, '>', $holdoutPath or die "$holdoutPath: $!"; }
open my $ta, '<', $tatoebaPath or die "$tatoebaPath: $!";
while (my $line = <$ta>)
{
    $line =~ s/\r?\n$//;
    my ($id, $lang, $text) = split /\t/, $line, 3;
    next unless defined $text && $id =~ /^\d+$/;
    if ($id % 10 == 0)
    {
        print $holdout "$text\n" if $holdout;
        next;
    }
    my $start = 1;
    while ($text =~ /(\p{L}+)|([.!?:"\x{00BF}\x{00A1}\x{201C}\x{201D}\x{00AB}\x{00BB}\x{2014}])/g)
    {
        if (defined $1)
        {
            my $w = $1;
            my $l = lc $w;
            $seen{$l}++;
            if (!$start)
            {
                if ($w eq $l) { $lowerCount{$l}++; }
                elsif ($w eq ucfirst $l) { $capCount{$l}++; }
            }
            $start = 0;
        }
        else
        {
            $start = 1;
        }
    }
}
close $ta;
close $holdout if $holdout;

my (%fullCount, @fullOrder);
open my $fu, '<', $fullPath or die "$fullPath: $!";
while (<$fu>)
{
    my ($w, $c) = split;
    next unless defined $c;
    push @fullOrder, $w unless exists $fullCount{$w};
    $fullCount{$w} += $c;
}
close $fu;

my %wikiCount;
open my $wi, '<', $wikiPath or die "$wikiPath: $!";
while (<$wi>)
{
    my ($w, $c) = split;
    $wikiCount{$w} = $c if defined $c && $w =~ $letters;
}
close $wi;

# Every form by its letters without accents, to find a word's accent twins.
sub Unaccented { my ($w) = @_; $w =~ s/([$accented])/$plain{$1}/g; return $w; }
my %byUnaccented;
for my $w (@fullOrder) { push @{ $byUnaccented{Unaccented($w)} }, $w if $w =~ $letters; }

# A word missing an accent that its accented twin has: subtitles drop
# accents all the time ("tambien", "despues", "numero"), so their counts
# can't tell. Tatoeba's edited sentences can: the plain form is dropped
# when the twin is used there far more often. Pairs that are both real
# and both common ("esta"/"est\x{e1}", "si"/"s\x{ed}", "tu"/"t\x{fa}",
# "el"/"\x{e9}l", "solo", "como") stay: Tatoeba uses both forms a lot.
# Only this direction: an accent typed where none belongs is rare, and an
# accented rare word ("d\x{e9}") must not go for being a twin of a common one.
# A plain form Tatoeba uses this often is a word of its own ("entro" is
# "I enter", "sabia" "wise", "mas" "but"), whatever its twin.
my $accentRatio = 20;
my $accentMinSeen = 20;
my $accentKeepSeen = 10;
my %droppedForAccent;
sub HasFarCommonerAccentedTwin
{
    my ($w) = @_;
    my $mine = $seen{$w} // 0;
    return 0 if $mine >= $accentKeepSeen;
    for my $i (0 .. length($w) - 1)
    {
        my $c = substr($w, $i, 1);
        next unless $accentsOf{$c};
        for my $a (@{ $accentsOf{$c} })
        {
            my $twin = substr($w, 0, $i) . $a . substr($w, $i + 1);
            my $theirs = $seen{$twin} // 0;
            if ($theirs >= $accentMinSeen && $theirs >= $accentRatio * ($mine + 1))
            {
                $droppedForAccent{$w} = $twin;
                return 1;
            }
        }
    }
    return 0;
}

# Subtitles have common misspellings often enough to make the list, where
# they'd count as correct and never be fixed. Same rule as the other
# builders: one edit (deletion, insertion, substitution, transposition)
# away from a word at least 20x as frequent, and (nearly) absent from
# Tatoeba. Taking an accent away is not counted as such an edit (see
# HasFarCommonerAccentedTwin for the other way round).
sub IsLikelyMisspelling
{
    my ($w) = @_;
    my $limit = 20 * $fullCount{$w};
    my $n = length $w;
    my @alphabet = ('a' .. 'z', split(//, $accented));
    for my $i (0 .. $n - 1)
    {
        my $mine = substr($w, $i, 1);
        my $deleted = substr($w, 0, $i) . substr($w, $i + 1);
        return 1 if ($fullCount{$deleted} // 0) > $limit;
        if ($i < $n - 1)
        {
            my $swapped = substr($w, 0, $i) . substr($w, $i + 1, 1) . $mine . substr($w, $i + 2);
            return 1 if ($fullCount{$swapped} // 0) > $limit;
        }
        for my $c (@alphabet)
        {
            next if $c eq $mine;
            next if ($plain{$mine} // '') eq $c;
            my $replaced = substr($w, 0, $i) . $c . substr($w, $i + 1);
            return 1 if ($fullCount{$replaced} // 0) > $limit;
        }
    }
    for my $i (0 .. $n)
    {
        for my $c (@alphabet)
        {
            my $inserted = substr($w, 0, $i) . $c . substr($w, $i);
            return 1 if ($fullCount{$inserted} // 0) > $limit;
        }
    }
    return 0;
}

# An accent on the wrong vowel, or an extra one ("t\x{e1}mbien" for
# "tambi\x{e9}n"): the subtitles have such spellings too. Tatoeba is too
# small to tell a rare real form ("public\x{f3}" next to "p\x{fa}blico") from
# them, Wikipedia's edited text is better: the misplaced one is hardly
# ever written there, next to its far commoner twin. Only near zero: real
# first-person forms are rare in an encyclopedia too ("act\x{fa}o" next
# to "actu\x{f3}", "celebr\x{e9}" next to "c\x{e9}lebre"). Costs a few
# rare real forms ("fri\x{f3}", "reban\x{f3}").
my $misplacedRatio = 100;
my $misplacedMinWiki = 1000;
my $misplacedMaxWiki = 10;
sub HasMisplacedAccent
{
    my ($w) = @_;
    return 0 unless $w =~ /[\x{e1}\x{e9}\x{ed}\x{f3}\x{fa}\x{fc}]/;
    return 0 if ($seen{$w} // 0) >= $accentKeepSeen;
    my $mine = $wikiCount{$w} // 0;
    return 0 if $mine >= $misplacedMaxWiki;
    for my $twin (@{ $byUnaccented{Unaccented($w)} })
    {
        next if $twin eq $w || $twin !~ /[$accented]/;
        my $theirs = $wikiCount{$twin} // 0;
        if ($theirs >= $misplacedMinWiki && $theirs >= $misplacedRatio * ($mine + 1))
        {
            $droppedForAccent{$w} = $twin;
            return 1;
        }
    }
    return 0;
}

my (@chosen, %chosen);
my ($droppedEnglish, $droppedMisspelt, $droppedAccent) = (0, 0, 0);
for my $w (@fullOrder)
{
    last if @chosen >= $maxWords;
    next unless $w =~ $letters;
    my $seenHere = $seen{$w} // 0;
    # One-letter words: only the real ones ("a", "y", "o", "e", "u").
    next if length($w) == 1 && $w !~ /^[ayoeu]$/;
    # Short ones are mostly fragments and noise unless real sentences use them.
    next if length($w) <= 3 && $seenHere < 3;
    # English isn't wanted: only with evidence it's used in Spanish too.
    if ($english{$w} && $seenHere < 3) { ++$droppedEnglish; next; }
    if (HasFarCommonerAccentedTwin($w) || HasMisplacedAccent($w)) { ++$droppedAccent; next; }
    if ($seenHere < 3 && IsLikelyMisspelling($w)) { ++$droppedMisspelt; next; }
    push @chosen, $w;
    $chosen{$w} = 1;
}

# Casing. With enough Tatoeba evidence: capitalized (a proper noun),
# lowercase, or both ("Mar\x{ed}a" is a name, "Paz"/"paz" both) with the
# count split by usage. Otherwise lowercase.
my $minEvidence = 5;
sub Forms
{
    my ($w, $count) = @_;
    my $lower = $lowerCount{$w} // 0;
    my $cap = $capCount{$w} // 0;
    my $n = $lower + $cap;
    if ($n >= $minEvidence)
    {
        my $share = $cap / $n;
        return ([ucfirst $w, $count]) if $share >= 0.85;
        return ([$w, $count]) if $share <= 0.15;
        my $capPart = int($count * $share + 0.5);
        $capPart = 1 if $capPart < 1;
        $capPart = $count - 1 if $capPart >= $count;
        return ([ucfirst $w, $capPart], [$w, $count - $capPart]) if $count > 1;
    }
    return ([$w, $count]);
}

my @lines;
push @lines, Forms($_, $fullCount{$_}) for @chosen;
my $i = 0;
my %order = map { $_->[0] => $i++ } @lines;
open my $out, '>', $outPath or die "$outPath: $!";
binmode $out, ':raw:encoding(UTF-8)';
for my $line (sort { $b->[1] <=> $a->[1] || $order{$a->[0]} <=> $order{$b->[0]} } @lines)
{
    print $out "$line->[0] $line->[1]\n";
}
close $out;

# Names the main list doesn't have: words Tatoeba writes capitalized mid-
# sentence nearly always, seen a few times, and known to the subtitles. The names list only applies to
# words the main list lacks (SuggestionEngine).
sub HasAccentedTwinIn
{
    my ($w, $set) = @_;
    for my $i (0 .. length($w) - 1)
    {
        for my $a (@{ $accentsOf{substr($w, $i, 1)} // [] })
        {
            return 1 if $set->{substr($w, 0, $i) . $a . substr($w, $i + 1)};
        }
    }
    return 0;
}
my @names;
for my $w (sort { ($capCount{$b} // 0) <=> ($capCount{$a} // 0) || $a cmp $b } keys %capCount)
{
    next if $chosen{$w} || $w !~ $letters || length($w) < 3;
    my $cap = $capCount{$w};
    my $n = $cap + ($lowerCount{$w} // 0);
    next unless $cap >= 3 && $cap >= 0.95 * $n;
    # Seen in the subtitles too: Tatoeba alone has its contributors'
    # villages and pet names.
    next if ($fullCount{$w} // 0) < 20;
    # Not a word missing its accent ("Nino" would keep "nino" from "ni\x{f1}o").
    next if HasAccentedTwinIn($w, \%chosen);
    # An English word the main list left out stays out here too.
    next if $english{$w};
    push @names, $w;
}
open my $no, '>', $namesOutPath or die "$namesOutPath: $!";
binmode $no, ':raw:encoding(UTF-8)';
print $no "$_ 1\n" for @names;
close $no;

printf STDERR "%d words, %d lines; dropped: %d English, %d missing an accent, %d misspelt; %d names\n",
    scalar(@chosen), scalar(@lines), $droppedEnglish, $droppedAccent, $droppedMisspelt, scalar(@names);
if ($ENV{PI_ACCENT_REPORT})
{
    for my $w (sort { ($fullCount{$b} // 0) <=> ($fullCount{$a} // 0) } keys %droppedForAccent)
    {
        printf STDERR "  %s (%d, tatoeba %d) -> %s (tatoeba %d)\n", $w, $fullCount{$w}, $seen{$w} // 0,
            $droppedForAccent{$w}, $seen{$droppedForAccent{$w}};
    }
}
