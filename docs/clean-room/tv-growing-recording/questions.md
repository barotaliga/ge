# tv-growing-recording: questions

The engine's TV (engine/tv, over engine/replay's replay file writer) gains handing a TV node a
recording that is still being written, as a replay file that grows: the recording's own bytes kept
on one packed track in blocks of a second, so unpacking gives the recording back byte for byte
whether the file is finished or still growing. A game gives its game name, its recording's bytes as
they come and its clock; the engine gives the rest. Every test and digest that reads such a file
must stay unchanged.

1. What is written when the broadcast begins?
2. What happens to bytes handed to it?
3. When is a block closed, and what goes into it?
4. What happens when the recording ends?
5. How does a TV node get only the bytes it has not had?
6. What does a viewer who joins late get?
