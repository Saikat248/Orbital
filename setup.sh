#!/bin/bash

# Create directories 
mkdir -p $HOME/.visz/font
mkdir -p $HOME/.visz/shaders

# Copy the assets to the users home directory 
cp thirdparty/font/Inter-Bold.ttf $HOME/.visz/font
cp shiny.vs shiny.fs $HOME/.visz/shaders
