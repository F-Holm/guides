//! The command line, as types. clap derives the parser, the help and the
//! errors from them. Doc comments are the help text.

use std::path::PathBuf;

use clap::{Args, Parser, Subcommand, ValueEnum};

use crate::filter::Filter;

/// Query JSON Lines files
///
/// Each line of the input is a JSON object. Lines that are not valid are
/// reported and skipped, unless --strict is given.
#[derive(Debug, Parser)]
#[command(version, propagate_version = true, after_help = EXIT_CODES)]
pub struct Cli {
    #[command(flatten)]
    pub global: Global,
    #[command(subcommand)]
    pub command: Command,
}

const EXIT_CODES: &str = "\
Exit codes:
  0  at least one line matched
  1  no line matched
  2  an error";

/// Options that every subcommand accepts, before or after its name.
#[derive(Debug, Args)]
pub struct Global {
    /// When to use colors
    #[arg(
        long,
        global = true,
        value_enum,
        default_value_t,
        env = "JL_COLOR",
        value_name = "WHEN"
    )]
    pub color: Color,
    /// Stop at the first invalid line
    #[arg(long, global = true)]
    pub strict: bool,
    /// Do not report invalid lines
    #[arg(short, long, global = true, conflicts_with = "strict")]
    pub quiet: bool,
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, ValueEnum)]
pub enum Color {
    /// Only if the output is a terminal
    #[default]
    Auto,
    Always,
    Never,
}

#[derive(Debug, Subcommand)]
pub enum Command {
    /// Print the lines that match every filter
    #[command(visible_alias = "g")]
    Grep(Grep),
    /// Count lines, grouped by the value of a field
    Count(Count),
    /// Print a shell's completion script
    Completions { shell: clap_complete::Shell },
}

/// What to read, and which lines to keep: shared by several subcommands.
#[derive(Debug, Args)]
pub struct Selection {
    /// Keep lines where a field has a value: KEY=VALUE, or with !=, <, <=, >, >=
    ///
    /// Repeat it to require several conditions. Use dots for nested fields,
    /// as in user.name=ana.
    #[arg(short = 'w', long = "where", value_name = "FILTER")]
    pub filters: Vec<Filter>,
    /// Files to read; none, or -, is standard input
    #[arg(value_name = "FILE")]
    pub files: Vec<PathBuf>,
}

#[derive(Debug, Args)]
pub struct Grep {
    #[command(flatten)]
    pub selection: Selection,
    /// Print only these fields, separated by commas
    #[arg(short, long, value_delimiter = ',', value_name = "FIELD")]
    pub fields: Vec<String>,
    /// How to print each line
    #[arg(short, long, value_enum, default_value_t)]
    pub output: Output,
    /// Stop after this many matches
    #[arg(short = 'n', long, value_name = "N", value_parser = clap::value_parser!(u64).range(1..))]
    pub limit: Option<u64>,
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, ValueEnum)]
pub enum Output {
    /// JSON, one object per line
    #[default]
    Json,
    /// key=value pairs
    Logfmt,
    /// Only the values, separated by tabs
    Tsv,
}

#[derive(Debug, Args)]
pub struct Count {
    /// The field to group by
    #[arg(short, long, value_name = "FIELD")]
    pub by: String,
    #[command(flatten)]
    pub selection: Selection,
    /// Print only the N most frequent values
    #[arg(short, long, value_name = "N")]
    pub top: Option<usize>,
}

#[cfg(test)]
mod tests {
    use clap::CommandFactory;
    use clap::error::ErrorKind;

    use super::*;

    /// Finds mistakes in the definitions (duplicate flags, impossible
    /// defaults) that otherwise only panic when that subcommand is used.
    #[test]
    fn the_definition_is_consistent() {
        Cli::command().debug_assert();
    }

    fn kind(args: &[&str]) -> ErrorKind {
        Cli::try_parse_from([&["jl"], args].concat())
            .unwrap_err()
            .kind()
    }

    #[test]
    fn global_options_go_anywhere() {
        for args in [["jl", "--strict", "grep"], ["jl", "grep", "--strict"]] {
            assert!(Cli::try_parse_from(args).unwrap().global.strict);
        }
    }

    #[test]
    fn fields_can_be_repeated_or_separated() {
        let cli = Cli::try_parse_from(["jl", "g", "-f", "a,b", "-f", "c"]).unwrap();
        let Command::Grep(g) = cli.command else {
            panic!("not grep")
        };
        assert_eq!(g.fields, ["a", "b", "c"]);
    }

    #[test]
    fn errors() {
        assert_eq!(
            kind(&["-q", "--strict", "grep"]),
            ErrorKind::ArgumentConflict
        );
        assert_eq!(kind(&["grep", "-n", "0"]), ErrorKind::ValueValidation);
        assert_eq!(kind(&["grep", "-w", "level"]), ErrorKind::ValueValidation);
        assert_eq!(kind(&["grep", "-o", "xml"]), ErrorKind::InvalidValue);
        assert_eq!(kind(&["count"]), ErrorKind::MissingRequiredArgument);
        assert_eq!(kind(&["gerp"]), ErrorKind::InvalidSubcommand);
        assert_eq!(kind(&["--help"]), ErrorKind::DisplayHelp);
    }
}
