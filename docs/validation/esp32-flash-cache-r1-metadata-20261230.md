# R1 source-metadata preparation negative

On 30 December 2026, R1 manifest preparation stopped before writing a manifest
or starting a Python owner, compiler or guest. The already accepted B1 products
were unchanged. The controller source was
`4f39c06dc4228d88ae56d9c4fc7bc9c66cdeff04`.

The bundled PowerShell 7.7.0 / .NET 11.0.0 preparation stored command rows as
`System.Collections.Specialized.OrderedDictionary` values. There were four
native rows, eleven C qtest rows and seven Python-controller rows: 22 total.
However, `(rows | Measure-Object -Property guests -Sum).Sum` produced no numeric
sum, so the ordinary mandatory cardinality gate rejected the proposal.

A separate file-only construction check retained all seven family rows and
showed the same behavior. Projecting each row's numeric value explicitly gave
38 Python-controller starts; the eleven qtest rows add 22, making 60. The unit
rows add zero. This was a metadata-reader problem, not an empty test graph or
a model/compiler result.

The original preparer was preserved byte-for-byte in
`.build/fc-r1-01/freeze-metadata-negative-01.ps1`, SHA-256
`a21562ae173134f24eebf340501789e92bc06805a921694ad97ff043fad0afb2`.
The source-only negative receipt is `metadata-negative-01.json`, SHA-256
`77749288a8a2c6abde34a89f65bd22a12b21be9acdf9e33d461211edb9d34272`.
The corrected preparer uses an explicit integer accumulator over each retained
row and still requires both exactly 22 commands and 60 starts before writing.
It changes no controller, binary, oracle, threshold or test selection.

The resulting unexecuted R1 manifest is
`9b7968919c771c9089f2f47b0d9be135d9e18cb72f7d553bd5a664f565cd37c0`.
It binds 49,242 inputs and remains subject to the main reviewer's separate
source/product/resource admission. Neither preparation success nor this report
admits a test or erases the original negative.
