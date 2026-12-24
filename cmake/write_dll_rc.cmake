# Write a resource script embedding one DLL as RCDATA id 1.
# Run with -DDLL_PATH=<plugin file> -DRC_OUT=<script path> -P.
file(WRITE "${RC_OUT}" "1 RCDATA \"${DLL_PATH}\"\n")