.DELETE_ON_ERROR:
.DEFAULT_GOAL := default

AWK = nawk
SED = sed
ASCIIDOCTOR = asciidoctor
PANDOC = pandoc
PDF_ENGINE = xelatex

VOLUMES =
VOLUMES += Iris_Number_System-01-Volume_I_Fundamentals
VOLUMES += Iris_Number_System-02-Volume_II_Number_Theory_etc
VOLUMES += Iris_Number_System-03-Volume_III_Geometry_Algebra_etc
VOLUMES += Iris_Number_System-04-Volume_IV_Physics_etc
VOLUMES += Iris_Number_System-05-Volume_V_Spectral_Analysis_etc
VOLUMES += Iris_Number_System-06-Volume_VI_Fractals
VOLUMES += Iris_Number_System-07-Volume_VII_Typefaces
VOLUMES += Iris_Number_System-08-Volume_VIII_Physical_Chemistry

#
# The reference book is difficult to keep typesetted and I am not as
# fond of the notion as I once was.
#
#VOLUMES += Iris_Number_System-Reference_Book

PAPERS =
PAPERS += m_res_numerical_analysis_and_statistical_mechanics
PAPERS += closed_form_geometric_ratios_physical_constants
PAPERS += new_constants_and_discrete_ideal_gas
PAPERS += master_field_equation_energy_work
PAPERS += gravitation_as_refraction_in_the_unified_field
PAPERS += riemann_hypothesis_concise_proof
PAPERS += zoom_lens_analysis
PAPERS += numerals_and_taylors_theorem
PAPERS += mathematics_of_proportions
PAPERS += helical_mesh_paragraph_typesetting
PAPERS += newtons_gravitation_from_heaviside_maxwell

default: all
all: $(addsuffix .pdf, $(VOLUMES)) $(addsuffix .pdf, $(PAPERS))


.PHONY: clean

define preprocess-adoc
$(AWK) < $(1) > $(2) ' \
/^\*Proof:\*$$/ { print; print ""; next } \
/^\*\*Proof:\*\*$$/ { print; print ""; next } \
/^_Proof:_$$/ { print; print ""; next } \
/^__Proof:__$$/ { print; print ""; next } \
/^\* **[^[:space:]]/ { print ""; print; next } \
/^1\. **[^[:space:]]/ { print ""; print; next } \
/^=[[:space:]]+A Concise Proof of the Riemann Hypothesis in Conformal Geometric Algebra and Jaynesian Inference[[:space:]]*$$/ { \
  print "= A Concise Proof of the Riemann Hypothesis in Conformal Geometric Algebra and pass:[<br>] Jaynesian Inference"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Fundamentals[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume I: pass:[<br>] Fundamentals"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Number Theory, Analysis, Probability Theory, Statistics[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume II: Applications to Number Theory, Analysis, Probability Theory, Statistics"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Geometry, Algebra, Representations, Topology, Lattices, Categories, Combinatorics[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume III: Applications to Geometry, Algebra, Representations, Topology, Lattices, Categories, Combinatorics"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Physics, Chemistry, Astronomy, Engineering, Communications, Time-Binding[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume IV: Applications to Physics, Chemistry, Astronomy, Engineering, Communications, Time-Binding"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Spectral Theory, Circuit Theory, Transmission Theory, Electronics, Computing[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume V: Applications to Spectral Theory, Circuit Theory, Transmission Theory, Electronics, Computing"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Fractals[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume VI: Applications to Fractals"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Digital Typeface Design[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume VII: Applications to Digital Typeface Design"; \
  next \
} \
/^=[[:space:]]+The Iris Number System: Applications to Physical Chemistry and Chemical Physics[[:space:]]*$$/ { \
  print "= The Iris Number System, Volume VIII: Applications to Physical Chemistry and Chemical Physics"; \
  next \
} \
{ print } \
'
endef

%.html: %.adoc
	$(call preprocess-adoc,$(<),$(*).preproc.adoc)
	$(ASCIIDOCTOR) -S safe -b html5 $(*).preproc.adoc -o $(@)
	rm $(*).preproc.adoc
.PHONY: clean-html
clean-html::
	-rm -f *.html *.preproc.adoc
clean:: clean-html

%.pdf: %.html header.tex fix-greek.lua GNUmakefile
	$(PANDOC) -f html+tex_math_single_backslash \
	          -t pdf \
	          --pdf-engine=$(PDF_ENGINE) \
	          --lua-filter=fix-greek.lua \
	          --lua-filter=chapter-newpage.lua \
	          -V documentclass=book \
	          -V classoption=oneside \
	          -V classoption=fleqn \
	          -V linestretch=1.05 \
	          -V fontsize=12pt \
	          -H header.tex \
	          -M title="" \
	          $(<) -o $(@)
.PHONY: clean-pdf
clean-pdf::
	-rm -f *.pdf
clean:: clean-pdf
