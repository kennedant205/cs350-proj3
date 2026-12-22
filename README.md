# proj3 CS350: Custom Shell Implementation

This project implements a shell terminal based on an already provided command-line
parser. The goals were to practice multiprocess programming and the corresponding operating-system
APIs.

# Features

The shell supports the following features:

## Basic command parsing
- A command is a sequence of words separated by blanks and terminated by a control operator or
the end of the line. The first word generally specifies an executable program, such as echo or
a user-provided program; the remaining words are its arguments. For example, in the following
command

`echo hello operating systems`

`echo` is the program name, and `“hello”`, `“operating”`, and `“systems”` are its three arguments.
The provided parser also recognizes exit as a special command. The following control operators
are supported by the command-line parser. Input and output redirection operators < and > are
described separately below.

| Control operator | Meaning |
|:----------------:|:-------:|
| \<newline> | Command delimiter |
| ; | Command delimiter |
| \| | Pipe |
| & |Background execution |

## Parsing of multiple commands in the same line
Multiple separate commands or pipelines can appear on the same line, separated by “;”. The
parser represents their sequence; the implementation executes the foreground commands or
pipelines in order.

## Parsing of command pipeline
Pipes let you use the output of a program as the input of another one. A pipe operator is denoted
by “|”. Commands connected by one or more pipe operators form a pipeline. For example, with
'cat os.txt | head -7 | tail -5'
The last 5 lines of the first 7 lines (i.e., lines 3-7) in the text file “os.txt” are output to the terminal.

## Parsing of command input and output redirection.
The command-line parser supports parsing of the following two redirection operators:
• >, which redirects stdout to a file following the operator
• <, which redirects stdin from a file following the operator
For example, `“ls -l > result.txt”` writes the result of `“ls -l”` to the file `“result.txt”`
(instead of to the terminal).

## Parsing of command background execution
If a command is terminated by the control operator “&”, the parser records it as a background
command. The shell implementation executes it asynchronously.

## Parsing of built-in “exit” command
The provided parser recognizes exit as a special command and terminates the shell when that
command is parsed.

## Ctrl-C to terminate the current foreground command/program
Ctrl-C interrupts the running foreground command or foreground pipeline without terminating the shell or any
unrelated background job. If no foreground process is running, print the message “Ctrl-C catched.
But currently there is no foreground process running.”
